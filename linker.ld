/* Where each part of the kernel goes in memory. */
ENTRY(_start)

SECTIONS
{
    /* The BIOS and screen memory live below 1 MB, so start right at 1 MB. */
    . = 1M;
    kernel_start = .;

    .text ALIGN(4K) : {
        KEEP(*(.multiboot))
        *(.text .text.*)
    }

    .rodata ALIGN(4K) : {
        *(.rodata .rodata.*)
    }

    /* Paging makes everything before this point read-only. */
    .data ALIGN(4K) : {
        kernel_writable_start = .;
        *(.data .data.*)
    }

    .bss ALIGN(4K) : {
        *(COMMON)
        *(.bss .bss.*)
    }

    kernel_end = .;

    /DISCARD/ : {
        *(.comment)
        *(.eh_frame*)
        *(.note*)
    }
}
