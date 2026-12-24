/*
 * ZENO OS kernel linker script.
 * Phase 1 layout: loaded at 1 MiB, identity-mapped (VA == PA).
 * The Multiboot2 header must sit in the first 32 KiB of the image.
 */
ENTRY(_start)

SECTIONS
{
    . = 0x100000;
    kernel_start = .;

    .multiboot ALIGN(8) :
    {
        KEEP(*(.multiboot))
    }

    .text ALIGN(4096) :
    {
        *(.text .text.*)
    }

    .rodata ALIGN(4096) :
    {
        *(.rodata .rodata.*)
    }

    .data ALIGN(4096) :
    {
        *(.data .data.*)
    }

    .bss ALIGN(4096) :
    {
        *(COMMON)
        *(.bss .bss.*)
    }

    kernel_end = .;

    /DISCARD/ :
    {
        *(.comment)
        *(.eh_frame*)
        *(.note*)
    }
}
