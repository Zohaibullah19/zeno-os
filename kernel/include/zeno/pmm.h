#ifndef ZENO_PMM_H
#define ZENO_PMM_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <zeno/boot_info.h>

/*
 * Physical memory manager (Phase 2).
 *
 * Bitmap frame allocator over 4 KiB frames, initialized from the boot
 * memory map. Only regions the bootloader reports as usable RAM are
 * allocatable; the first MiB, the kernel image, the boot information
 * structure and the framebuffer are explicitly reserved on top of
 * that. Frames at or above 4 GiB are not managed yet because the
 * kernel identity map covers 4 GiB (see docs/IMPLEMENTATION_STATUS).
 */

#define ZENO_PAGE_SIZE 4096ULL

typedef struct {
    uint64_t total_frames;     /* frames in usable regions (< 4 GiB) */
    uint64_t free_frames;      /* currently allocatable */
    uint64_t allocated_frames; /* handed out by pmm_alloc_* */
    uint64_t reserved_frames;  /* usable-region frames held back */
} zeno_pmm_stats_t;

void pmm_init(const zeno_boot_info_t *boot);

/* Allocate one 4 KiB-aligned frame. Returns its physical address, or
 * 0 on failure (frame 0 is always reserved, so 0 is a safe sentinel). */
uint64_t pmm_alloc_frame(void);

/* Allocate `count` physically contiguous frames. 0 on failure. */
uint64_t pmm_alloc_frames(size_t count);

/* Free a frame previously returned by pmm_alloc_frame(s). Returns
 * false (and changes nothing) for unaligned, reserved, never
 * allocated, or double-freed frames. */
bool pmm_free_frame(uint64_t phys);
bool pmm_free_frames(uint64_t phys, size_t count);

void pmm_get_stats(zeno_pmm_stats_t *out);

#endif
