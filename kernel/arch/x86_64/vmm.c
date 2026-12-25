#include <zeno/vmm.h>
#include <zeno/pmm.h>
#include <zeno/printk.h>
#include <zeno/panic.h>
#include <zeno/string.h>

/*
 * x86-64 virtual memory manager.
 *
 * Builds its own PML4 at init: the first 4 GiB identity-mapped with
 * 2 MiB large pages (present + writable, supervisor), matching the
 * bootstrap tables in entry.S, then loads it into CR3. Because the
 * mapping is identity, switching tables cannot move the kernel.
 *
 * vmm_map()/vmm_unmap() work at 4 KiB granularity. Mapping inside a
 * 2 MiB identity region first splits the large page into a page
 * table whose 512 entries reproduce the identity mapping, then the
 * single target entry is replaced. TLB entries are invalidated with
 * invlpg on every change.
 */

#define PTE_PRESENT   (1ULL << 0)
#define PTE_WRITABLE  (1ULL << 1)
#define PTE_USER      (1ULL << 2)
#define PTE_NO_CACHE  (1ULL << 4)
#define PTE_LARGE     (1ULL << 7)
#define PTE_NX        (1ULL << 63)
#define PTE_ADDR_MASK 0x000FFFFFFFFFF000ULL

#define IDENTITY_LIMIT (4ULL * 1024 * 1024 * 1024)
#define LARGE_PAGE_SIZE (2ULL * 1024 * 1024)

static uint64_t *pml4;
static bool nx_enabled;

static uint64_t *alloc_table(void) {
    uint64_t phys = pmm_alloc_frame();
    if (phys == 0)
        return NULL;
    uint64_t *table = (uint64_t *)(uintptr_t)phys; /* identity mapped */
    kmemset(table, 0, ZENO_PAGE_SIZE);
    return table;
}

static void invlpg(uint64_t virt) {
    __asm__ volatile ("invlpg (%0)" : : "r"(virt) : "memory");
}

static uint64_t flags_to_pte(uint64_t flags) {
    uint64_t pte = PTE_PRESENT;
    if (flags & VMM_WRITE)
        pte |= PTE_WRITABLE;
    if (flags & VMM_USER)
        pte |= PTE_USER;
    if (flags & VMM_NO_CACHE)
        pte |= PTE_NO_CACHE;
    if ((flags & VMM_NO_EXEC) && nx_enabled)
        pte |= PTE_NX;
    return pte;
}

static uint64_t pte_to_flags(uint64_t pte) {
    uint64_t flags = 0;
    if (pte & PTE_WRITABLE)
        flags |= VMM_WRITE;
    if (pte & PTE_USER)
        flags |= VMM_USER;
    if (pte & PTE_NO_CACHE)
        flags |= VMM_NO_CACHE;
    if (pte & PTE_NX)
        flags |= VMM_NO_EXEC;
    return flags;
}

void vmm_init(void) {
    /* Enable EFER.NXE when the CPU supports NX, so VMM_NO_EXEC is
     * real instead of silently ignored. CPUID 0x80000001 EDX bit 20. */
    uint32_t eax, ebx, ecx, edx;
    __asm__ volatile ("cpuid"
                      : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
                      : "a"(0x80000000u));
    nx_enabled = false;
    if (eax >= 0x80000001u) {
        __asm__ volatile ("cpuid"
                          : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
                          : "a"(0x80000001u));
        if (edx & (1u << 20)) {
            uint32_t lo, hi;
            __asm__ volatile ("rdmsr" : "=a"(lo), "=d"(hi)
                              : "c"(0xC0000080u));
            lo |= (1u << 11); /* EFER.NXE */
            __asm__ volatile ("wrmsr" : : "a"(lo), "d"(hi),
                              "c"(0xC0000080u));
            nx_enabled = true;
        }
    }

    pml4 = alloc_table();
    uint64_t *pdpt = alloc_table();
    if (!pml4 || !pdpt)
        kpanic("VMM: could not allocate page tables");
    pml4[0] = (uint64_t)(uintptr_t)pdpt | PTE_PRESENT | PTE_WRITABLE;

    for (int i = 0; i < 4; i++) { /* 4 PDs x 1 GiB = 4 GiB identity */
        uint64_t *pd = alloc_table();
        if (!pd)
            kpanic("VMM: could not allocate page directory");
        pdpt[i] = (uint64_t)(uintptr_t)pd | PTE_PRESENT | PTE_WRITABLE;
        for (int j = 0; j < 512; j++) {
            uint64_t phys = ((uint64_t)i << 30) + ((uint64_t)j << 21);
            pd[j] = phys | PTE_PRESENT | PTE_WRITABLE | PTE_LARGE;
        }
    }

    __asm__ volatile ("mov %0, %%cr3" : :
                      "r"((uint64_t)(uintptr_t)pml4) : "memory");
    kprintf("[MM] VMM: own page tables, 4 GiB identity (2 MiB "
            "pages), NX %s\n",
            nx_enabled ? "enabled" : "unavailable");
}

bool vmm_nx_enabled(void) {
    return nx_enabled;
}

/* Walk to the page-directory entry for `virt`, creating intermediate
 * tables when `create` is set. Returns NULL when unmapped (or on
 * allocation failure with create). */
static uint64_t *walk_to_pd(uint64_t virt, bool create) {
    uint64_t pml4_idx = (virt >> 39) & 0x1FF;
    uint64_t pdpt_idx = (virt >> 30) & 0x1FF;
    uint64_t pd_idx = (virt >> 21) & 0x1FF;

    if (!(pml4[pml4_idx] & PTE_PRESENT)) {
        if (!create)
            return NULL;
        uint64_t *table = alloc_table();
        if (!table)
            return NULL;
        pml4[pml4_idx] = (uint64_t)(uintptr_t)table |
                         PTE_PRESENT | PTE_WRITABLE | PTE_USER;
    }
    uint64_t *pdpt = (uint64_t *)(uintptr_t)(pml4[pml4_idx] &
                                             PTE_ADDR_MASK);
    if (!(pdpt[pdpt_idx] & PTE_PRESENT)) {
        if (!create)
            return NULL;
        uint64_t *table = alloc_table();
        if (!table)
            return NULL;
        pdpt[pdpt_idx] = (uint64_t)(uintptr_t)table |
                         PTE_PRESENT | PTE_WRITABLE | PTE_USER;
    }
    if (pdpt[pdpt_idx] & PTE_LARGE)
        return NULL; /* 1 GiB pages are never created by this VMM */
    uint64_t *pd = (uint64_t *)(uintptr_t)(pdpt[pdpt_idx] &
                                           PTE_ADDR_MASK);
    return &pd[pd_idx];
}

/* Split a 2 MiB large-page PD entry into a page table reproducing
 * the identity mapping at 4 KiB granularity. */
static bool split_large_page(uint64_t *pde, uint64_t virt) {
    uint64_t base = *pde & ~(LARGE_PAGE_SIZE - 1) & PTE_ADDR_MASK;
    uint64_t flags = *pde & (PTE_WRITABLE | PTE_USER | PTE_NO_CACHE);
    uint64_t *pt = alloc_table();
    if (!pt)
        return false;
    for (int i = 0; i < 512; i++)
        pt[i] = (base + (uint64_t)i * ZENO_PAGE_SIZE) |
                PTE_PRESENT | flags;
    *pde = (uint64_t)(uintptr_t)pt | PTE_PRESENT | PTE_WRITABLE |
           PTE_USER;
    /* The whole 2 MiB range may have cached large-page TLB entries. */
    uint64_t region = virt & ~(LARGE_PAGE_SIZE - 1);
    for (uint64_t addr = region; addr < region + LARGE_PAGE_SIZE;
         addr += ZENO_PAGE_SIZE)
        invlpg(addr);
    return true;
}

bool vmm_map(uint64_t virt, uint64_t phys, uint64_t flags) {
    if ((virt % ZENO_PAGE_SIZE) != 0 || (phys % ZENO_PAGE_SIZE) != 0)
        return false;
    uint64_t *pde = walk_to_pd(virt, true);
    if (!pde)
        return false;
    if (!(*pde & PTE_PRESENT)) {
        uint64_t *pt = alloc_table();
        if (!pt)
            return false;
        *pde = (uint64_t)(uintptr_t)pt | PTE_PRESENT | PTE_WRITABLE |
               PTE_USER;
    } else if (*pde & PTE_LARGE) {
        if (!split_large_page(pde, virt))
            return false;
    }
    uint64_t *pt = (uint64_t *)(uintptr_t)(*pde & PTE_ADDR_MASK);
    pt[(virt >> 12) & 0x1FF] = (phys & PTE_ADDR_MASK) |
                               flags_to_pte(flags);
    invlpg(virt);
    return true;
}

bool vmm_unmap(uint64_t virt) {
    if ((virt % ZENO_PAGE_SIZE) != 0)
        return false;
    uint64_t *pde = walk_to_pd(virt, false);
    if (!pde || !(*pde & PTE_PRESENT) || (*pde & PTE_LARGE))
        return false; /* not mapped at 4 KiB granularity */
    uint64_t *pt = (uint64_t *)(uintptr_t)(*pde & PTE_ADDR_MASK);
    uint64_t *pte = &pt[(virt >> 12) & 0x1FF];
    if (!(*pte & PTE_PRESENT))
        return false;
    *pte = 0;
    invlpg(virt);
    return true;
}

bool vmm_translate(uint64_t virt, uint64_t *out_phys,
                   uint64_t *out_flags) {
    uint64_t *pde = walk_to_pd(virt, false);
    if (!pde || !(*pde & PTE_PRESENT))
        return false;
    if (*pde & PTE_LARGE) {
        if (out_phys)
            *out_phys = (*pde & ~(LARGE_PAGE_SIZE - 1) &
                         PTE_ADDR_MASK) +
                        (virt & (LARGE_PAGE_SIZE - 1));
        if (out_flags)
            *out_flags = pte_to_flags(*pde);
        return true;
    }
    uint64_t *pt = (uint64_t *)(uintptr_t)(*pde & PTE_ADDR_MASK);
    uint64_t pte = pt[(virt >> 12) & 0x1FF];
    if (!(pte & PTE_PRESENT))
        return false;
    if (out_phys)
        *out_phys = (pte & PTE_ADDR_MASK) + (virt & (ZENO_PAGE_SIZE - 1));
    if (out_flags)
        *out_flags = pte_to_flags(pte);
    return true;
}
