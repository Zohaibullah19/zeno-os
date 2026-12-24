#include <zeno/gdt_idt.h>
#include <zeno/string.h>

/*
 * Minimal 64-bit GDT: null, kernel code, kernel data.
 * User segments and a TSS arrive with ring-3 support (Phase 4).
 */
typedef struct {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_mid;
    uint8_t  access;
    uint8_t  granularity;
    uint8_t  base_high;
} __attribute__((packed)) gdt_entry_t;

typedef struct {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed)) gdt_pointer_t;

static gdt_entry_t gdt[3];
static gdt_pointer_t gdt_ptr;

extern void gdt_flush(gdt_pointer_t *ptr);

static void gdt_set(int index, uint8_t access, uint8_t granularity) {
    gdt[index].limit_low = 0xFFFF;
    gdt[index].base_low = 0;
    gdt[index].base_mid = 0;
    gdt[index].access = access;
    gdt[index].granularity = granularity;
    gdt[index].base_high = 0;
}

void gdt_init(void) {
    gdt_ptr.limit = sizeof(gdt) - 1;
    gdt_ptr.base = (uint64_t)(uintptr_t)&gdt;
    gdt_set(0, 0x00, 0x00); /* null */
    gdt_set(1, 0x9A, 0xA0); /* kernel code: present, ring 0, exec/read, long mode */
    gdt_set(2, 0x92, 0xA0); /* kernel data: present, ring 0, read/write */
    gdt_flush(&gdt_ptr);
}
