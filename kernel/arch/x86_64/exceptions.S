/*
 * CPU exception stubs (vectors 0-31).
 * Each stub normalizes the stack (dummy error code where the CPU does
 * not push one), saves all general-purpose registers, and calls
 * exception_handler() with a pointer to zeno_interrupt_frame_t.
 */

    .section .text
    .code64

    .macro EXCEPTION_NOERR vector
    .global exception_stub_\vector
exception_stub_\vector:
    push $0                          /* dummy error code */
    push $\vector
    jmp exception_common
    .endm

    .macro EXCEPTION_ERR vector
    .global exception_stub_\vector
exception_stub_\vector:
    push $\vector                    /* CPU already pushed error code */
    jmp exception_common
    .endm

    EXCEPTION_NOERR 0
    EXCEPTION_NOERR 1
    EXCEPTION_NOERR 2
    EXCEPTION_NOERR 3
    EXCEPTION_NOERR 4
    EXCEPTION_NOERR 5
    EXCEPTION_NOERR 6
    EXCEPTION_NOERR 7
    EXCEPTION_ERR   8
    EXCEPTION_NOERR 9
    EXCEPTION_ERR   10
    EXCEPTION_ERR   11
    EXCEPTION_ERR   12
    EXCEPTION_ERR   13
    EXCEPTION_ERR   14
    EXCEPTION_NOERR 15
    EXCEPTION_NOERR 16
    EXCEPTION_ERR   17
    EXCEPTION_NOERR 18
    EXCEPTION_NOERR 19
    EXCEPTION_NOERR 20
    EXCEPTION_ERR   21
    EXCEPTION_NOERR 22
    EXCEPTION_NOERR 23
    EXCEPTION_NOERR 24
    EXCEPTION_NOERR 25
    EXCEPTION_NOERR 26
    EXCEPTION_NOERR 27
    EXCEPTION_NOERR 28
    EXCEPTION_ERR   29
    EXCEPTION_ERR   30
    EXCEPTION_NOERR 31

exception_common:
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
    call exception_handler
    /* exception_handler never returns in Phase 1; halt if it ever does */
    cli
1:
    hlt
    jmp 1b

    .section .rodata
    .align 8
    .global exception_stubs
exception_stubs:
    .quad exception_stub_0
    .quad exception_stub_1
    .quad exception_stub_2
    .quad exception_stub_3
    .quad exception_stub_4
    .quad exception_stub_5
    .quad exception_stub_6
    .quad exception_stub_7
    .quad exception_stub_8
    .quad exception_stub_9
    .quad exception_stub_10
    .quad exception_stub_11
    .quad exception_stub_12
    .quad exception_stub_13
    .quad exception_stub_14
    .quad exception_stub_15
    .quad exception_stub_16
    .quad exception_stub_17
    .quad exception_stub_18
    .quad exception_stub_19
    .quad exception_stub_20
    .quad exception_stub_21
    .quad exception_stub_22
    .quad exception_stub_23
    .quad exception_stub_24
    .quad exception_stub_25
    .quad exception_stub_26
    .quad exception_stub_27
    .quad exception_stub_28
    .quad exception_stub_29
    .quad exception_stub_30
    .quad exception_stub_31

    .section .note.GNU-stack, "", @progbits
