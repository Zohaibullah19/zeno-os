/*
 * Hardware IRQ stubs (IRQ0-15 -> IDT vectors 32-47).
 * Same frame layout as the exception stubs, but the common path
 * returns with iretq: save registers, call irq_dispatch(), restore,
 * drop the vector/error pair, and resume the interrupted code.
 */

    .section .text
    .code64

    .macro IRQ_STUB irq
    .global irq_stub_\irq
irq_stub_\irq:
    push $0                          /* dummy error code */
    push $(32 + \irq)                /* vector */
    jmp irq_common
    .endm

    IRQ_STUB 0
    IRQ_STUB 1
    IRQ_STUB 2
    IRQ_STUB 3
    IRQ_STUB 4
    IRQ_STUB 5
    IRQ_STUB 6
    IRQ_STUB 7
    IRQ_STUB 8
    IRQ_STUB 9
    IRQ_STUB 10
    IRQ_STUB 11
    IRQ_STUB 12
    IRQ_STUB 13
    IRQ_STUB 14
    IRQ_STUB 15

    /* Software yield interrupt (vector 0x30), same frame/return path
     * as hardware IRQs so cooperative and preemptive switches share
     * one mechanism. */
    .global yield_stub
yield_stub:
    push $0
    push $0x30
    jmp irq_common

irq_common:
    push %rax
    push %rbx
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %rbp
    push %r8
    push %r9
    push %r10
    push %r11
    push %r12
    push %r13
    push %r14
    push %r15
    mov %rsp, %rdi
    call irq_dispatch
    test %rax, %rax
    jz 1f
    mov %rax, %rsp          /* context switch: resume other thread */
1:
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rbp
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rbx
    pop %rax
    add $16, %rsp                    /* vector + dummy error code */
    iretq

    .section .rodata
    .align 8
    .global irq_stubs
irq_stubs:
    .quad irq_stub_0
    .quad irq_stub_1
    .quad irq_stub_2
    .quad irq_stub_3
    .quad irq_stub_4
    .quad irq_stub_5
    .quad irq_stub_6
    .quad irq_stub_7
    .quad irq_stub_8
    .quad irq_stub_9
    .quad irq_stub_10
    .quad irq_stub_11
    .quad irq_stub_12
    .quad irq_stub_13
    .quad irq_stub_14
    .quad irq_stub_15

    .section .note.GNU-stack, "", @progbits
