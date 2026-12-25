#include <zeno/selftest.h>
#include <zeno/pmm.h>
#include <zeno/vmm.h>
#include <zeno/heap.h>
#include <zeno/timer.h>
#include <zeno/printk.h>
#include <zeno/console.h>
#include <zeno/panic.h>
#include <zeno/string.h>
#include <stdint.h>

/*
 * Phase 2 boot self-tests. Each check prints nothing on success; the
 * group line reports PASS. Any failure panics with the check name,
 * so `make test` cannot pass on a broken allocator or timer.
 */

static int checks_run;
static int checks_failed;

#define CHECK(name, cond)                                              \
    do {                                                               \
        checks_run++;                                                  \
        if (!(cond)) {                                                 \
            checks_failed++;                                           \
            kprintf_color(ZENO_COLOR_ERR,                              \
                          "[TEST] FAIL: %s\n", name);                  \
        }                                                              \
    } while (0)

static void test_pmm(void) {
    int failed_before = checks_failed;
    zeno_pmm_stats_t before, after;
    pmm_get_stats(&before);

    uint64_t a = pmm_alloc_frame();
    uint64_t b = pmm_alloc_frame();
    uint64_t c = pmm_alloc_frames(4);
    CHECK("pmm alloc returns frames", a != 0 && b != 0 && c != 0);
    CHECK("pmm frames are 4 KiB aligned",
          (a % ZENO_PAGE_SIZE) == 0 && (b % ZENO_PAGE_SIZE) == 0 &&
          (c % ZENO_PAGE_SIZE) == 0);
    CHECK("pmm frames are distinct", a != b && a != c && b != c);
    CHECK("pmm frames are above the reserved first MiB",
          a >= 0x100000 && b >= 0x100000 && c >= 0x100000);

    pmm_get_stats(&after);
    CHECK("pmm accounting tracks allocations",
          after.allocated_frames == before.allocated_frames + 6 &&
          after.free_frames == before.free_frames - 6);

    /* Write through the identity map to prove the frames are RAM. */
    volatile uint64_t *pa = (volatile uint64_t *)(uintptr_t)a;
    *pa = 0x5A454E4F504D4D21ULL;
    CHECK("pmm frame is writable RAM", *pa == 0x5A454E4F504D4D21ULL);

    CHECK("pmm free works", pmm_free_frame(a));
    CHECK("pmm double free rejected", !pmm_free_frame(a));
    CHECK("pmm unaligned free rejected", !pmm_free_frame(b + 1));
    CHECK("pmm reserved frame free rejected", !pmm_free_frame(0x1000));
    CHECK("pmm contiguous free works", pmm_free_frames(c, 4));
    CHECK("pmm single free works", pmm_free_frame(b));

    pmm_get_stats(&after);
    CHECK("pmm accounting restored after frees",
          after.allocated_frames == before.allocated_frames &&
          after.free_frames == before.free_frames);

    if (checks_failed == failed_before)
    kprintf("[TEST] PMM frame alloc/free/alignment/accounting: "
            "PASS\n");
}

static void test_vmm(void) {
    int failed_before = checks_failed;
    /* A scratch virtual page inside the identity range; mapping it
     * exercises the 2 MiB -> 4 KiB split path. */
    const uint64_t virt = 0x40000000ULL; /* 1 GiB */
    uint64_t frame = pmm_alloc_frame();
    CHECK("vmm backing frame allocated", frame != 0);

    uint64_t phys = 0, flags = 0;
    CHECK("vmm identity translate before map",
          vmm_translate(virt, &phys, &flags) && phys == virt);

    CHECK("vmm map 4 KiB page",
          vmm_map(virt, frame, VMM_WRITE | VMM_NO_EXEC));
    CHECK("vmm translate after map",
          vmm_translate(virt, &phys, &flags) && phys == frame &&
          (flags & VMM_WRITE) != 0 && (flags & VMM_USER) == 0);
    if (vmm_nx_enabled())
        CHECK("vmm NX flag applied", (flags & VMM_NO_EXEC) != 0);

    volatile uint64_t *via_virt = (volatile uint64_t *)(uintptr_t)virt;
    volatile uint64_t *via_phys = (volatile uint64_t *)(uintptr_t)frame;
    *via_virt = 0x5A454E4F564D4D21ULL;
    CHECK("vmm write via virt visible via phys",
          *via_phys == 0x5A454E4F564D4D21ULL);

    /* Neighbour page in the split region keeps its identity map. */
    CHECK("vmm split preserves neighbour identity",
          vmm_translate(virt + ZENO_PAGE_SIZE, &phys, &flags) &&
          phys == virt + ZENO_PAGE_SIZE);

    CHECK("vmm unmap works", vmm_unmap(virt));
    CHECK("vmm translate fails after unmap",
          !vmm_translate(virt, &phys, &flags));
    CHECK("vmm double unmap rejected", !vmm_unmap(virt));
    CHECK("vmm unaligned map rejected",
          !vmm_map(virt + 1, frame, VMM_WRITE));

    /* Restore the identity mapping for the scratch page. */
    CHECK("vmm identity restore",
          vmm_map(virt, virt, VMM_WRITE));
    pmm_free_frame(frame);

    if (checks_failed == failed_before)
    kprintf("[TEST] VMM map/unmap/flags/TLB/split: PASS\n");
}

static void test_heap(void) {
    int failed_before = checks_failed;
    zeno_heap_stats_t before, after;
    heap_get_stats(&before);

    uint8_t *a = kmalloc(64);
    uint8_t *b = kmalloc(128);
    uint8_t *c = kcalloc(16, 4);
    CHECK("heap alloc returns memory", a && b && c);
    CHECK("heap payloads are 16 B aligned",
          ((uintptr_t)a % 16) == 0 && ((uintptr_t)b % 16) == 0 &&
          ((uintptr_t)c % 16) == 0);
    CHECK("heap blocks do not overlap",
          a + 64 <= b || b + 128 <= a);
    bool zeroed = true;
    for (int i = 0; i < 64; i++)
        if (c[i] != 0)
            zeroed = false;
    CHECK("kcalloc zeroes memory", zeroed);

    for (int i = 0; i < 64; i++)
        a[i] = (uint8_t)(i ^ 0x5A);
    uint8_t *grown = krealloc(a, 512);
    CHECK("krealloc grows block", grown != NULL);
    bool preserved = grown != NULL;
    if (grown)
        for (int i = 0; i < 64; i++)
            if (grown[i] != (uint8_t)(i ^ 0x5A))
                preserved = false;
    CHECK("krealloc preserves contents", preserved);

    uint8_t *aligned = kmalloc_aligned(100, 256);
    CHECK("kmalloc_aligned honors 256 B alignment",
          aligned && ((uintptr_t)aligned % 256) == 0);
    if (aligned)
        aligned[0] = 0xAB;
    CHECK("aligned block free works", kfree(aligned));

    CHECK("heap free works", kfree(grown) && kfree(b) && kfree(c));
    CHECK("heap double free rejected", !kfree(b));
    int stack_var = 0;
    CHECK("heap wild free rejected", !kfree(&stack_var));
    CHECK("heap free(NULL) is a no-op", kfree(NULL));

    /* Coalescing: after freeing everything above, one large block
     * must fit again. */
    uint8_t *big = kmalloc(200 * 1024);
    CHECK("heap coalescing allows 200 KiB alloc", big != NULL);
    if (big) {
        big[0] = 1;
        big[200 * 1024 - 1] = 2;
        CHECK("large heap block writable at both ends",
              big[0] == 1 && big[200 * 1024 - 1] == 2);
        kfree(big);
    }

    heap_get_stats(&after);
    CHECK("heap accounting restored",
          after.live_blocks == before.live_blocks &&
          after.used_bytes == before.used_bytes);
    CHECK("heap invalid frees counted",
          after.invalid_frees == before.invalid_frees + 2);
    kprintf("[MM] Heap stats: %lu KiB total, %lu B used, "
            "%lu invalid frees rejected\n",
            after.total_bytes / 1024, after.used_bytes,
            after.invalid_frees);
    if (checks_failed == failed_before)
    kprintf("[TEST] Heap alloc/realloc/align/coalesce/"
            "invalid-free: PASS\n");
}

static void test_timer(void) {
    uint64_t start = timer_ticks();
    timer_wait_ticks(20); /* 200 ms at 100 Hz */
    uint64_t end = timer_ticks();
    CHECK("timer ticks advance", end >= start + 20);
    kprintf("[TEST] Timer ticks advancing: %lu -> %lu at %u Hz: "
            "PASS\n", start, end, timer_frequency());
}

void selftest_run_phase2(void) {
    checks_run = 0;
    checks_failed = 0;
    test_pmm();
    test_vmm();
    test_heap();
    test_timer();
    if (checks_failed != 0)
        kpanic("Phase 2 self-tests failed (see [TEST] FAIL lines)");
    kprintf_color(ZENO_COLOR_OK,
                  "[TEST] Phase 2 self-tests: %d/%d checks passed\n",
                  checks_run, checks_run);
}
