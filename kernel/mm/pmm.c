#include <zeno/pmm.h>
#include <zeno/printk.h>
#include <zeno/panic.h>
#include <zeno/string.h>

/*
 * Bitmap physical frame allocator.
 *
 * Three bitmaps over the first 4 GiB (the identity-mapped range):
 *   usable_map    - frame lies in a bootloader-reported usable region
 *   reserved_map  - frame is held back (kernel, framebuffer, ...)
 *   allocated_map - frame is currently handed out
 * A frame is allocatable iff usable && !reserved && !allocated.
 * Keeping the states separate lets pmm_free_frame() reject reserved
 * frames and double frees instead of silently corrupting accounting.
 *
 * 4 GiB / 4 KiB = 1,048,576 frames = 128 KiB per bitmap, in BSS
 * (inside the kernel image, so the kernel reservation covers them).
 */

#define PMM_MAX_PHYS   (4ULL * 1024 * 1024 * 1024)
#define PMM_MAX_FRAMES (PMM_MAX_PHYS / ZENO_PAGE_SIZE)
#define PMM_BITMAP_WORDS (PMM_MAX_FRAMES / 64)

static uint64_t usable_map[PMM_BITMAP_WORDS];
static uint64_t reserved_map[PMM_BITMAP_WORDS];
static uint64_t allocated_map[PMM_BITMAP_WORDS];
static zeno_pmm_stats_t stats;
static uint64_t alloc_hint; /* next frame index to try first */

extern char kernel_start;
extern char kernel_end;

static bool bit_test(const uint64_t *map, uint64_t frame) {
    return (map[frame / 64] >> (frame % 64)) & 1ULL;
}

static void bit_set(uint64_t *map, uint64_t frame) {
    map[frame / 64] |= (1ULL << (frame % 64));
}

static void bit_clear(uint64_t *map, uint64_t frame) {
    map[frame / 64] &= ~(1ULL << (frame % 64));
}

static uint64_t align_down(uint64_t value, uint64_t align) {
    return value & ~(align - 1);
}

static uint64_t align_up(uint64_t value, uint64_t align) {
    return (value + align - 1) & ~(align - 1);
}

/* Mark every frame overlapping [base, base+length) as allocated
 * (reserved). Only frames inside usable regions affect accounting. */
static void reserve_range(uint64_t base, uint64_t length) {
    if (length == 0 || base >= PMM_MAX_PHYS)
        return;
    uint64_t start = align_down(base, ZENO_PAGE_SIZE);
    uint64_t end = align_up(base + length, ZENO_PAGE_SIZE);
    if (end > PMM_MAX_PHYS)
        end = PMM_MAX_PHYS;
    for (uint64_t addr = start; addr < end; addr += ZENO_PAGE_SIZE) {
        uint64_t frame = addr / ZENO_PAGE_SIZE;
        if (bit_test(usable_map, frame) &&
            !bit_test(reserved_map, frame) &&
            !bit_test(allocated_map, frame)) {
            bit_set(reserved_map, frame);
            stats.free_frames--;
            stats.reserved_frames++;
        }
    }
}

void pmm_init(const zeno_boot_info_t *boot) {
    kmemset(usable_map, 0, sizeof(usable_map));
    kmemset(reserved_map, 0, sizeof(reserved_map));
    kmemset(allocated_map, 0, sizeof(allocated_map));
    kmemset(&stats, 0, sizeof(stats));
    alloc_hint = 0;

    /* Pass 1: frames in usable regions become candidates. */
    for (size_t i = 0; i < boot->mem_region_count; i++) {
        const zeno_mem_region_t *region = &boot->mem_regions[i];
        if (region->type != 1) /* 1 = usable RAM (Multiboot2) */
            continue;
        uint64_t start = align_up(region->base, ZENO_PAGE_SIZE);
        uint64_t end = align_down(region->base + region->length,
                                  ZENO_PAGE_SIZE);
        if (start >= PMM_MAX_PHYS)
            continue;
        if (end > PMM_MAX_PHYS)
            end = PMM_MAX_PHYS;
        for (uint64_t addr = start; addr < end; addr += ZENO_PAGE_SIZE) {
            uint64_t frame = addr / ZENO_PAGE_SIZE;
            if (!bit_test(usable_map, frame)) {
                bit_set(usable_map, frame);
                stats.total_frames++;
                stats.free_frames++;
            }
        }
    }

    /* Pass 2: hold back everything the kernel already depends on. */
    reserve_range(0, 0x100000); /* first MiB: IVT/BDA/VGA/BIOS area */
    reserve_range((uint64_t)(uintptr_t)&kernel_start,
                  (uint64_t)((uintptr_t)&kernel_end -
                             (uintptr_t)&kernel_start));
    if (boot->boot_info_size > 0)
        reserve_range(boot->boot_info_addr, boot->boot_info_size);
    if (boot->framebuffer.present)
        reserve_range(boot->framebuffer.address,
                      (uint64_t)boot->framebuffer.pitch *
                          boot->framebuffer.height);

    if (stats.free_frames == 0)
        kpanic("PMM: no usable physical frames in boot memory map");

    kprintf("[MM] PMM: %lu frames total, %lu free (%lu MiB), "
            "%lu reserved\n",
            stats.total_frames, stats.free_frames,
            stats.free_frames * ZENO_PAGE_SIZE / (1024 * 1024),
            stats.reserved_frames);
}

static bool frame_allocatable(uint64_t frame) {
    return frame < PMM_MAX_FRAMES &&
           bit_test(usable_map, frame) &&
           !bit_test(reserved_map, frame) &&
           !bit_test(allocated_map, frame);
}

uint64_t pmm_alloc_frames(size_t count) {
    if (count == 0 || count > stats.free_frames)
        return 0;

    /* First-fit scan starting at the hint, wrapping once. */
    for (int pass = 0; pass < 2; pass++) {
        uint64_t begin = (pass == 0) ? alloc_hint : 0;
        uint64_t limit = (pass == 0) ? PMM_MAX_FRAMES : alloc_hint;
        uint64_t run_start = 0;
        size_t run_length = 0;
        for (uint64_t frame = begin; frame < limit; frame++) {
            if (frame_allocatable(frame)) {
                if (run_length == 0)
                    run_start = frame;
                if (++run_length == count) {
                    for (size_t i = 0; i < count; i++)
                        bit_set(allocated_map, run_start + i);
                    stats.free_frames -= count;
                    stats.allocated_frames += count;
                    alloc_hint = run_start + count;
                    if (alloc_hint >= PMM_MAX_FRAMES)
                        alloc_hint = 0;
                    return run_start * ZENO_PAGE_SIZE;
                }
            } else {
                run_length = 0;
            }
        }
    }
    return 0;
}

uint64_t pmm_alloc_frame(void) {
    return pmm_alloc_frames(1);
}

bool pmm_free_frames(uint64_t phys, size_t count) {
    if (count == 0 || (phys % ZENO_PAGE_SIZE) != 0)
        return false;
    uint64_t first = phys / ZENO_PAGE_SIZE;
    if (first + count > PMM_MAX_FRAMES)
        return false;
    /* Validate the whole run before changing anything: every frame
     * must be usable, not reserved, and currently allocated. This
     * catches double frees and wild frees. */
    for (size_t i = 0; i < count; i++) {
        uint64_t frame = first + i;
        if (!bit_test(usable_map, frame) ||
            bit_test(reserved_map, frame) ||
            !bit_test(allocated_map, frame))
            return false;
    }
    for (size_t i = 0; i < count; i++)
        bit_clear(allocated_map, first + i);
    stats.free_frames += count;
    stats.allocated_frames -= count;
    if (first < alloc_hint)
        alloc_hint = first;
    return true;
}

bool pmm_free_frame(uint64_t phys) {
    return pmm_free_frames(phys, 1);
}

void pmm_get_stats(zeno_pmm_stats_t *out) {
    *out = stats;
}
