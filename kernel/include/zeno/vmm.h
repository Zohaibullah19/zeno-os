#ifndef ZENO_VMM_H
#define ZENO_VMM_H

#include <stdint.h>
#include <stdbool.h>

/*
 * Virtual memory manager (Phase 2, x86-64).
 *
 * The kernel keeps an identity map (VA == PA) for the first 4 GiB,
 * built from 2 MiB large pages. vmm_map()/vmm_unmap() operate on
 * individual 4 KiB pages: mapping inside a 2 MiB region splits that
 * large page into a page table first, preserving the identity
 * mapping of the other 511 pages. Every map/unmap invalidates the
 * affected TLB entry with invlpg.
 *
 * Limits (honest): single kernel address space, no higher-half
 * layout, no per-process tables yet (Phase 4), identity region is
 * writable+executable (W^X hardening is Phase 10).
 */

#define VMM_WRITE    (1ULL << 0) /* writable; clear = read-only */
#define VMM_USER     (1ULL << 1) /* ring-3 accessible; clear = supervisor */
#define VMM_NO_EXEC  (1ULL << 2) /* NX bit (needs CPU NX + EFER.NXE) */
#define VMM_NO_CACHE (1ULL << 3) /* cache-disable (device memory) */

void vmm_init(void);

/* Map one 4 KiB page. Both addresses must be page-aligned.
 * Returns false on bad alignment or page-table allocation failure. */
bool vmm_map(uint64_t virt, uint64_t phys, uint64_t flags);

/* Remove a 4 KiB mapping and invalidate its TLB entry.
 * Returns false if the page was not mapped at 4 KiB granularity. */
bool vmm_unmap(uint64_t virt);

/* Translate a virtual address. On success stores the physical
 * address and the VMM_* flags of the mapping. Works for both 4 KiB
 * and 2 MiB (identity) mappings. */
bool vmm_translate(uint64_t virt, uint64_t *out_phys, uint64_t *out_flags);

bool vmm_nx_enabled(void);

#endif
