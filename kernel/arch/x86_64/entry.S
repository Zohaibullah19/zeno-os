/*
 * ZENO OS Multiboot2 entry point (32-bit protected mode -> long mode).
 *
 * GRUB loads the kernel ELF at 1 MiB and jumps here with:
 *   EAX = 0x36d76289 (Multiboot2 magic)
 *   EBX = physical address of the Multiboot2 information structure
 *
 * This stub builds identity-mapped page tables for the first 4 GiB
 * (2 MiB pages), enables PAE + long mode, and calls kmain() in 64-bit
 * mode. Kernel virtual addresses equal physical addresses in Phase 1;
 * a higher-half layout is evaluated with the Phase 2 memory manager.
 */

    .section .multiboot, "a"
    .align 8
multiboot_header:
    .long 0xe85250d6                 /* Multiboot2 magic */
    .long 0                          /* architecture: i386 protected mode */
    .long multiboot_header_end - multiboot_header
    .long -(0xe85250d6 + 0 + (multiboot_header_end - multiboot_header))

    /* Framebuffer request tag (optional: boot continues without it) */
    .align 8
    .short 5                         /* type: framebuffer */
    .short 1                         /* flags: optional */
    .long 20                         /* size */
    .long 1280                       /* width */
    .long 720                        /* height */
    .long 32                         /* depth */

    /* End tag */
    .align 8
    .short 0
    .short 0
    .long 8
multiboot_header_end:

    .section .bss
    .align 4096
pml4:
    .skip 4096
pdpt:
    .skip 4096
pd:
    .skip 4096 * 4                   /* 4 page directories = 4 GiB */
    .align 16
stack_bottom:
    .skip 65536                      /* 64 KiB boot stack */
stack_top:

    .section .data
    .align 8
mb2_magic:
    .long 0
mb2_info:
    .long 0

    .section .rodata
    .align 8
gdt64:
    .quad 0                          /* null */
    .quad 0x00AF9A000000FFFF         /* kernel code, long mode */
    .quad 0x00AF92000000FFFF         /* kernel data */
gdt64_ptr:
    .short gdt64_ptr - gdt64 - 1
    .quad gdt64

    .section .text
    .code32
    .global _start
_start:
    mov $stack_top, %esp
    mov %eax, mb2_magic
    mov %ebx, mb2_info

    /* PML4[0] -> PDPT */
    mov $pdpt, %eax
    or $0x3, %eax                    /* present + writable */
    mov %eax, pml4

    /* PDPT[0..3] -> PD[0..3] */
    mov $pd, %eax
    or $0x3, %eax
    mov %eax, pdpt
    add $4096, %eax
    mov %eax, pdpt + 8
    add $4096, %eax
    mov %eax, pdpt + 16
    add $4096, %eax
    mov %eax, pdpt + 24

    /* Identity-map 4 GiB with 2 MiB pages: present + writable + PS */
    mov $pd, %edi
    mov $0x83, %eax
    mov $2048, %ecx
1:
    mov %eax, (%edi)
    movl $0, 4(%edi)
    add $0x200000, %eax
    add $8, %edi
    loop 1b

    /* Enable PAE */
    mov %cr4, %eax
    or $0x20, %eax
    mov %eax, %cr4

    /* Load page table root */
    mov $pml4, %eax
    mov %eax, %cr3

    /* Enable long mode (EFER.LME) */
    mov $0xC0000080, %ecx
    rdmsr
    or $0x100, %eax
    wrmsr

    /* Enable paging + protection */
    mov %cr0, %eax
    or $0x80000001, %eax
    mov %eax, %cr0

    lgdt gdt64_ptr
    ljmp $0x08, $long_mode_entry

    .code64
long_mode_entry:
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %ss
    mov %ax, %fs
    mov %ax, %gs

    mov $stack_top, %rsp
    and $-16, %rsp

    mov mb2_magic, %edi
    mov mb2_info, %esi
    call kmain

    cli
2:
    hlt
    jmp 2b

/*
 * Reload segment registers after the C GDT is installed.
 * void gdt_flush(gdt_pointer_t *ptr)
 */
    .global gdt_flush
gdt_flush:
    lgdt (%rdi)
    push $0x08
    lea 1f(%rip), %rax
    push %rax
    lretq
1:
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %ss
    mov %ax, %fs
    mov %ax, %gs
    ret

    .section .note.GNU-stack, "", @progbits
