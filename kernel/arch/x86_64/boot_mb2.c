#include <zeno/boot_info.h>
#include <zeno/string.h>
#include <stdint.h>

/*
 * Multiboot2 boot adapter: parses the information structure GRUB
 * passes to the kernel and normalizes it into zeno_boot_info_t.
 * Tag layouts follow the Multiboot2 specification.
 */

#define MB2_MAGIC 0x36d76289u

#define MB2_TAG_END          0
#define MB2_TAG_BOOTLOADER   2
#define MB2_TAG_MMAP         6
#define MB2_TAG_FRAMEBUFFER  8

typedef struct {
    uint32_t type;
    uint32_t size;
} mb2_tag_t;

typedef struct {
    uint32_t type;
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;
} mb2_mmap_tag_t;

typedef struct {
    uint64_t base;
    uint64_t length;
    uint32_t type;
    uint32_t reserved;
} mb2_mmap_entry_t;

typedef struct {
    uint32_t type;
    uint32_t size;
    uint64_t address;
    uint32_t pitch;
    uint32_t width;
    uint32_t height;
    uint8_t  bpp;
    uint8_t  fb_type;
    uint16_t reserved;
    /* Color info follows when fb_type == 1 (direct RGB). */
    uint8_t  red_field_pos;
    uint8_t  red_mask_size;
    uint8_t  green_field_pos;
    uint8_t  green_mask_size;
    uint8_t  blue_field_pos;
    uint8_t  blue_mask_size;
} mb2_framebuffer_tag_t;

bool mb2_parse(uint32_t magic, uint32_t info_addr, zeno_boot_info_t *out) {
    if (magic != MB2_MAGIC || info_addr == 0)
        return false;

    kmemset(out, 0, sizeof(*out));
    out->bootloader_name = "Multiboot2 bootloader";

    uint8_t *ptr = (uint8_t *)(uintptr_t)info_addr;
    uint32_t total_size = *(uint32_t *)ptr;
    out->boot_info_addr = info_addr;
    out->boot_info_size = total_size;
    uint8_t *end = ptr + total_size;
    ptr += 8; /* total_size + reserved */

    while (ptr + sizeof(mb2_tag_t) <= end) {
        mb2_tag_t *tag = (mb2_tag_t *)ptr;
        if (tag->type == MB2_TAG_END)
            break;

        switch (tag->type) {
        case MB2_TAG_BOOTLOADER:
            out->bootloader_name = (const char *)(ptr + sizeof(mb2_tag_t));
            break;

        case MB2_TAG_MMAP: {
            mb2_mmap_tag_t *mmap = (mb2_mmap_tag_t *)ptr;
            uint8_t *entry_ptr = ptr + sizeof(mb2_mmap_tag_t);
            uint8_t *entry_end = ptr + tag->size;
            while (entry_ptr + sizeof(mb2_mmap_entry_t) <= entry_end) {
                mb2_mmap_entry_t *entry = (mb2_mmap_entry_t *)entry_ptr;
                if (out->mem_region_count < ZENO_MAX_MEM_REGIONS) {
                    zeno_mem_region_t *region =
                        &out->mem_regions[out->mem_region_count++];
                    region->base = entry->base;
                    region->length = entry->length;
                    region->type = entry->type;
                }
                out->total_ram_bytes += entry->length;
                if (entry->type == 1) /* usable RAM */
                    out->usable_ram_bytes += entry->length;
                entry_ptr += mmap->entry_size;
            }
            break;
        }

        case MB2_TAG_FRAMEBUFFER: {
            mb2_framebuffer_tag_t *fbt = (mb2_framebuffer_tag_t *)ptr;
            if (fbt->fb_type == 1) { /* direct RGB only */
                out->framebuffer.present = true;
                out->framebuffer.address = fbt->address;
                out->framebuffer.width = fbt->width;
                out->framebuffer.height = fbt->height;
                out->framebuffer.pitch = fbt->pitch;
                out->framebuffer.bpp = fbt->bpp;
                out->framebuffer.red_shift = fbt->red_field_pos;
                out->framebuffer.red_size = fbt->red_mask_size;
                out->framebuffer.green_shift = fbt->green_field_pos;
                out->framebuffer.green_size = fbt->green_mask_size;
                out->framebuffer.blue_shift = fbt->blue_field_pos;
                out->framebuffer.blue_size = fbt->blue_mask_size;
            }
            break;
        }

        default:
            break;
        }

        /* Tags are 8-byte aligned. */
        ptr += (tag->size + 7) & ~7u;
    }
    return true;
}
