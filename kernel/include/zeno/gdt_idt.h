#ifndef ZENO_GDT_IDT_H
#define ZENO_GDT_IDT_H

#include <stdint.h>

#define ZENO_KERNEL_CODE_SELECTOR 0x08
#define ZENO_KERNEL_DATA_SELECTOR 0x10

void gdt_init(void);
void idt_init(void);

/* Register frame built by the assembly exception stubs. */
typedef struct {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t vector;
    uint64_t error_code;
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
    uint64_t rsp;
    uint64_t ss;
} zeno_interrupt_frame_t;

void exception_handler(zeno_interrupt_frame_t *frame);

#endif
