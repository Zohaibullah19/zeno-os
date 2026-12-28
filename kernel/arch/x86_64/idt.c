#include <zeno/gdt_idt.h>
#include <zeno/printk.h>
#include <zeno/console.h>
#include <zeno/io.h>
#include <zeno/string.h>

typedef struct {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t  ist;
    uint8_t  type_attr;
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t reserved;
} __attribute__((packed)) idt_entry_t;

typedef struct {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed)) idt_pointer_t;

static idt_entry_t idt[256];
static idt_pointer_t idt_ptr;

/* Assembly stubs, one per CPU exception vector (0-31). */
extern void *exception_stubs[32];
/* Assembly stubs for hardware IRQs (vectors 32-47, see irq_stubs.S). */
extern void *irq_stubs[16];
extern void yield_stub(void);

static void idt_set(int vector, void *handler) {
    uint64_t addr = (uint64_t)(uintptr_t)handler;
    idt[vector].offset_low = addr & 0xFFFF;
    idt[vector].selector = ZENO_KERNEL_CODE_SELECTOR;
    idt[vector].ist = 0;
    idt[vector].type_attr = 0x8E; /* present, ring 0, interrupt gate */
    idt[vector].offset_mid = (addr >> 16) & 0xFFFF;
    idt[vector].offset_high = (addr >> 32) & 0xFFFFFFFF;
    idt[vector].reserved = 0;
}

void idt_init(void) {
    kmemset(idt, 0, sizeof(idt));
    for (int i = 0; i < 32; i++)
        idt_set(i, exception_stubs[i]);
    for (int i = 0; i < 16; i++)
        idt_set(32 + i, irq_stubs[i]);
    idt_set(0x30, yield_stub); /* scheduler software yield */
    idt_ptr.limit = sizeof(idt) - 1;
    idt_ptr.base = (uint64_t)(uintptr_t)&idt;
    __asm__ volatile ("lidt %0" : : "m"(idt_ptr));
}

static const char *exception_name(uint64_t vector) {
    static const char *names[32] = {
        "Divide-by-zero", "Debug", "Non-maskable interrupt", "Breakpoint",
        "Overflow", "Bound range exceeded", "Invalid opcode",
        "Device not available", "Double fault",
        "Coprocessor segment overrun", "Invalid TSS",
        "Segment not present", "Stack-segment fault",
        "General protection fault", "Page fault", "Reserved",
        "x87 floating-point exception", "Alignment check",
        "Machine check", "SIMD floating-point exception",
        "Virtualization exception", "Control protection exception",
        "Reserved", "Reserved", "Reserved", "Reserved", "Reserved",
        "Reserved", "Hypervisor injection exception",
        "VMM communication exception", "Security exception", "Reserved",
    };
    return vector < 32 ? names[vector] : "Unknown";
}

void exception_handler(zeno_interrupt_frame_t *frame) {
    uint64_t cr2 = 0;
    __asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));

    kprintf_color(ZENO_COLOR_ERR,
                  "\n[EXCEPTION] vector=%lu (%s) error=0x%lx\n",
                  frame->vector, exception_name(frame->vector),
                  frame->error_code);
    kprintf("  RIP=0x%016lx CS=0x%lx RFLAGS=0x%lx\n",
            frame->rip, frame->cs, frame->rflags);
    kprintf("  RSP=0x%016lx SS=0x%lx CR2=0x%016lx\n",
            frame->rsp, frame->ss, cr2);
    kprintf("  RAX=0x%016lx RBX=0x%016lx RCX=0x%016lx RDX=0x%016lx\n",
            frame->rax, frame->rbx, frame->rcx, frame->rdx);
    kprintf_color(ZENO_COLOR_ERR,
                  "[EXCEPTION] Halting. This is a kernel fault, not a "
                  "recoverable error yet.\n");

    for (;;)
        cpu_halt();
}
