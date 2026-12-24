/*
 * Kernel entry point. The Multiboot bootloader (QEMU, in our case) loads the
 * kernel into memory, switches the CPU to 32-bit protected mode, and jumps to
 * _start.
 */

.set MB_MAGIC,    0x1BADB002
.set MB_FLAGS,    (1 << 0) | (1 << 1)   /* align modules to 4 KB, ask for memory info */
.set MB_CHECKSUM, -(MB_MAGIC + MB_FLAGS)

/* Must sit in the first 8 KB of the kernel file, so linker.ld puts it first. */
.section .multiboot, "a"
.align 4
.long MB_MAGIC
.long MB_FLAGS
.long MB_CHECKSUM

/*
 * Multiboot doesn't give us a stack, so reserve 16 KB of our own. paging.c
 * leaves the page below it unmapped, to notice when the stack gets too big.
 */
.section .bss
.align 4096
.global boot_stack_guard
boot_stack_guard:
.skip 4096
stack_bottom:
.skip 16384
stack_top:

.section .text
.global _start
.type _start, @function
_start:
    mov $stack_top, %esp    /* the x86 stack grows down */
    xor %ebp, %ebp          /* marks where debugger backtraces end */
    cld                     /* C code expects the direction flag to be clear */

    sub $8, %esp            /* 8 + two arguments = 16 bytes, as the ABI requires */
    push %ebx               /* argument 2: address of the Multiboot info */
    push %eax               /* argument 1: magic number from the bootloader */
    call kernel_main

    cli
.Lhang:
    hlt
    jmp .Lhang
.size _start, . - _start
