#include <zeno/heap.h>
#include <zeno/pmm.h>
#include <zeno/printk.h>
#include <zeno/panic.h>
#include <zeno/string.h>

/*
 * Free-list kernel heap over 256 KiB of contiguous PMM frames.
 *
 * Layout: a doubly linked list of blocks covering the whole region.
 * Each block is [header 32 B][payload][tail canary slot 16 B], so
 * every block (and payload) stays 16-byte aligned. Payloads
 * are 16-byte aligned. Free blocks coalesce with both neighbours.
 * The header magic distinguishes live, free, and aligned-wrapper
 * blocks, which is what makes invalid/double-free detection cheap:
 * kfree() only accepts a pointer whose header is inside the heap,
 * has the live magic, and whose canary is intact.
 */

#define HEAP_FRAMES 64 /* 64 * 4 KiB = 256 KiB */
#define HEAP_ALIGN 16
#define HEADER_SIZE 32
#define CANARY_SIZE 16 /* 8 B canary + padding: keeps blocks 16 B aligned */
#define MIN_PAYLOAD 16

#define MAGIC_LIVE 0x5A454E4F4C495645ULL /* "ZENOLIVE" */
#define MAGIC_FREE 0x5A454E4F46524545ULL /* "ZENOFREE" */
#define MAGIC_WRAP 0x5A454E4F57524150ULL /* "ZENOWRAP" */
#define CANARY     0x5A454E4F43414E59ULL /* "ZENOCANY" */

typedef struct heap_block {
    uint64_t magic;
    uint64_t payload_size;      /* usable payload bytes */
    struct heap_block *prev;
    struct heap_block *next;
} heap_block_t;

_Static_assert(sizeof(heap_block_t) == HEADER_SIZE, "header must be 32 B");

static uint8_t *heap_base;
static uint64_t heap_size;
static heap_block_t *heap_head;
static zeno_heap_stats_t stats;

static uint64_t align_up_u64(uint64_t value, uint64_t align) {
    return (value + align - 1) & ~(align - 1);
}

static uint8_t *block_payload(heap_block_t *block) {
    return (uint8_t *)block + HEADER_SIZE;
}

static uint64_t block_total(const heap_block_t *block) {
    return HEADER_SIZE + block->payload_size + CANARY_SIZE;
}

static void write_canary(heap_block_t *block) {
    uint64_t *canary =
        (uint64_t *)(block_payload(block) + block->payload_size);
    *canary = CANARY;
}

static bool canary_intact(const heap_block_t *block) {
    const uint64_t *canary =
        (const uint64_t *)(block_payload((heap_block_t *)block) +
                           block->payload_size);
    return *canary == CANARY;
}

void heap_init(void) {
    uint64_t phys = pmm_alloc_frames(HEAP_FRAMES);
    if (phys == 0)
        kpanic("Heap: could not allocate backing frames");
    heap_base = (uint8_t *)(uintptr_t)phys; /* identity mapped */
    heap_size = HEAP_FRAMES * ZENO_PAGE_SIZE;

    heap_head = (heap_block_t *)heap_base;
    heap_head->magic = MAGIC_FREE;
    heap_head->payload_size = heap_size - HEADER_SIZE - CANARY_SIZE;
    heap_head->prev = NULL;
    heap_head->next = NULL;
    write_canary(heap_head);

    kmemset(&stats, 0, sizeof(stats));
    stats.total_bytes = heap_size;
    stats.free_bytes = heap_size;

    kprintf("[MM] Heap: %lu KiB at 0x%lx (free-list, 16 B alignment)\n",
            heap_size / 1024, phys);
}

/* Split `block` so its payload is exactly `payload` bytes, leaving
 * the remainder as a new free block. Caller guarantees the remainder
 * is large enough to be a block. */
static void split_block(heap_block_t *block, uint64_t payload) {
    uint64_t remainder = block->payload_size - payload;
    /* remainder covers the new header + payload + canary */
    heap_block_t *rest =
        (heap_block_t *)(block_payload(block) + payload + CANARY_SIZE);
    rest->magic = MAGIC_FREE;
    rest->payload_size = remainder - HEADER_SIZE - CANARY_SIZE;
    rest->prev = block;
    rest->next = block->next;
    if (rest->next)
        rest->next->prev = rest;
    block->next = rest;
    block->payload_size = payload;
    write_canary(block);
    write_canary(rest);
}

void *kmalloc(size_t size) {
    if (size == 0)
        size = MIN_PAYLOAD;
    uint64_t payload = align_up_u64(size, HEAP_ALIGN);

    for (heap_block_t *block = heap_head; block; block = block->next) {
        if (block->magic != MAGIC_FREE || block->payload_size < payload)
            continue;
        uint64_t leftover = block->payload_size - payload;
        if (leftover >= HEADER_SIZE + MIN_PAYLOAD + CANARY_SIZE)
            split_block(block, payload);
        block->magic = MAGIC_LIVE;
        write_canary(block);
        stats.used_bytes += block->payload_size;
        stats.free_bytes -= block_total(block);
        stats.live_blocks++;
        stats.total_allocs++;
        return block_payload(block);
    }
    return NULL;
}

void *kcalloc(size_t count, size_t size) {
    if (count != 0 && size > (size_t)-1 / count)
        return NULL;
    void *ptr = kmalloc(count * size);
    if (ptr)
        kmemset(ptr, 0, count * size);
    return ptr;
}

void *kmalloc_aligned(size_t size, size_t alignment) {
    if (alignment <= HEAP_ALIGN)
        return kmalloc(size);
    if ((alignment & (alignment - 1)) != 0 || alignment > ZENO_PAGE_SIZE)
        return NULL;
    /* Over-allocate, then place a wrapper header just before the
     * aligned payload pointing back at the real block. */
    uint8_t *raw = kmalloc(size + alignment + HEADER_SIZE);
    if (!raw)
        return NULL;
    uint64_t aligned = align_up_u64(
        (uint64_t)(uintptr_t)raw + HEADER_SIZE, alignment);
    heap_block_t *wrap = (heap_block_t *)(uintptr_t)(aligned - HEADER_SIZE);
    wrap->magic = MAGIC_WRAP;
    wrap->payload_size = size;
    wrap->prev = (heap_block_t *)raw; /* real payload to free */
    wrap->next = NULL;
    return (void *)(uintptr_t)aligned;
}

static bool ptr_in_heap(const void *ptr) {
    uint64_t addr = (uint64_t)(uintptr_t)ptr;
    uint64_t base = (uint64_t)(uintptr_t)heap_base;
    return addr >= base + HEADER_SIZE && addr < base + heap_size;
}

bool kfree(void *ptr) {
    if (!ptr)
        return true;
    if (!ptr_in_heap(ptr) || ((uintptr_t)ptr % HEAP_ALIGN) != 0) {
        stats.invalid_frees++;
        kprintf("[MM] Heap: invalid free rejected (0x%lx)\n",
                (uint64_t)(uintptr_t)ptr);
        return false;
    }
    heap_block_t *block =
        (heap_block_t *)((uint8_t *)ptr - HEADER_SIZE);
    if (block->magic == MAGIC_WRAP)
        return kfree(block->prev);
    if (block->magic != MAGIC_LIVE || !canary_intact(block)) {
        stats.invalid_frees++;
        kprintf("[MM] Heap: %s free rejected (0x%lx)\n",
                block->magic == MAGIC_FREE ? "double" : "invalid",
                (uint64_t)(uintptr_t)ptr);
        return false;
    }

    stats.used_bytes -= block->payload_size;
    stats.free_bytes += block_total(block);
    stats.live_blocks--;
    block->magic = MAGIC_FREE;

    /* Coalesce with the next block, then with the previous one. */
    if (block->next && block->next->magic == MAGIC_FREE) {
        heap_block_t *next = block->next;
        block->payload_size += HEADER_SIZE + next->payload_size +
                               CANARY_SIZE;
        block->next = next->next;
        if (block->next)
            block->next->prev = block;
        write_canary(block);
    }
    if (block->prev && block->prev->magic == MAGIC_FREE) {
        heap_block_t *prev = block->prev;
        prev->payload_size += HEADER_SIZE + block->payload_size +
                              CANARY_SIZE;
        prev->next = block->next;
        if (prev->next)
            prev->next->prev = prev;
        write_canary(prev);
    }
    return true;
}

void *krealloc(void *ptr, size_t new_size) {
    if (!ptr)
        return kmalloc(new_size);
    if (new_size == 0) {
        kfree(ptr);
        return NULL;
    }
    if (!ptr_in_heap(ptr))
        return NULL;
    heap_block_t *block = (heap_block_t *)((uint8_t *)ptr - HEADER_SIZE);
    uint64_t old_size;
    if (block->magic == MAGIC_WRAP)
        old_size = block->payload_size;
    else if (block->magic == MAGIC_LIVE)
        old_size = block->payload_size;
    else
        return NULL;
    if (new_size <= old_size)
        return ptr; /* shrink in place; block keeps its capacity */
    void *fresh = kmalloc(new_size);
    if (!fresh)
        return NULL;
    kmemcpy(fresh, ptr, (size_t)old_size);
    kfree(ptr);
    return fresh;
}

void heap_get_stats(zeno_heap_stats_t *out) {
    *out = stats;
}
