#ifndef ZENO_BOOT_INFO_H
#define ZENO_BOOT_INFO_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/*
 * Boot information normalized by the boot adapter (currently the
 * Multiboot2 adapter in kernel/arch/x86_64/boot_mb2.c) so the generic
 * kernel core never depends on a specific bootloader protocol.
 * See docs/architecture/ADR-0002-bootloader.md.
 */

#define ZENO_MAX_MEM_REGIONS 64

typedef struct {
    uint64_t base;
    uint64_t length;
    uint32_t type; /* 1 = usable RAM, anything else = reserved/other */
} zeno_mem_region_t;

typedef struct {
    bool     present;
    uint64_t address;       /* physical address of the linear framebuffer */
    uint32_t width;
    uint32_t height;
    uint32_t pitch;         /* bytes per scanline */
    uint8_t  bpp;
    uint8_t  red_shift,   red_size;
    uint8_t  green_shift, green_size;
    uint8_t  blue_shift,  blue_size;
} zeno_framebuffer_t;

typedef struct {
    const char          *bootloader_name;
    zeno_framebuffer_t   framebuffer;
    zeno_mem_region_t    mem_regions[ZENO_MAX_MEM_REGIONS];
    size_t               mem_region_count;
    uint64_t             boot_info_addr; /* boot structure itself, */
    uint64_t             boot_info_size; /* reserved by the PMM    */
    uint64_t             usable_ram_bytes;
    uint64_t             total_ram_bytes;
} zeno_boot_info_t;

#endif
