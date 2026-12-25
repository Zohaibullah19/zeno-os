#ifndef ZENO_HEAP_H
#define ZENO_HEAP_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/*
 * Kernel heap (Phase 2).
 *
 * Free-list allocator over a contiguous run of physical frames from
 * the PMM, identity-mapped like the rest of the kernel. Blocks carry
 * a header with a magic value; adjacent free blocks coalesce.
 * Payloads are 16-byte aligned by default; kmalloc_aligned() honors
 * larger power-of-two alignments up to one page.
 *
 * kfree() validates the pointer (inside the heap, aligned, live
 * magic, tail canary) and returns false instead of corrupting the
 * heap on invalid or double frees. Such attempts are counted.
 */

typedef struct {
    uint64_t total_bytes;
    uint64_t used_bytes;   /* payload bytes currently allocated */
    uint64_t free_bytes;   /* bytes in free blocks (incl. headers) */
    uint64_t live_blocks;
    uint64_t total_allocs;
    uint64_t invalid_frees;
} zeno_heap_stats_t;

void heap_init(void);

void *kmalloc(size_t size);
void *kcalloc(size_t count, size_t size);
void *kmalloc_aligned(size_t size, size_t alignment);
void *krealloc(void *ptr, size_t new_size);
bool kfree(void *ptr); /* kfree(NULL) is a no-op returning true */

void heap_get_stats(zeno_heap_stats_t *out);

#endif
