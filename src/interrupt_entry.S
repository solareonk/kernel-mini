#include "gdt.h"

/*
 * The CPU doesn't say which interrupt it is running, so each one gets its own
 * stub that pushes its number. Some exceptions also push an error code; the
 * rest get a 0 so the stack always looks the same to the C handler.
 */
.macro interrupt vector, has_error_code=0
    .section .rodata
    .long interrupt_\vector

    .section .text
interrupt_\vector:
    .if \has_error_code == 0
    push $0
    .endif
    push $\vector
    jmp interrupt_common
.endm

.section .rodata
.align 4
.global interrupt_stubs
interrupt_stubs:

/* 0-31: CPU exceptions */
interrupt 0
interrupt 1
interrupt 2
interrupt 3
interrupt 4
interrupt 5
interrupt 6
interrupt 7
interrupt 8, has_error_code=1
interrupt 9
interrupt 10, has_error_code=1
interrupt 11, has_error_code=1
interrupt 12, has_error_code=1
interrupt 13, has_error_code=1
interrupt 14, has_error_code=1
interrupt 15
interrupt 16
interrupt 17, has_error_code=1
interrupt 18
interrupt 19
interrupt 20
interrupt 21, has_error_code=1
interrupt 22
interrupt 23
interrupt 24
interrupt 25
interrupt 26
interrupt 27
interrupt 28
interrupt 29, has_error_code=1
interrupt 30, has_error_code=1
interrupt 31

/* 32-47: hardware, by way of the PIC */
interrupt 32
interrupt 33
interrupt 34
interrupt 35
interrupt 36
interrupt 37
interrupt 38
interrupt 39
interrupt 40
interrupt 41
interrupt 42
interrupt 43
interrupt 44
interrupt 45
interrupt 46
interrupt 47

/* SYSCALL_VECTOR */
.section .rodata
.global syscall_stub
syscall_stub:
interrupt 128

.section .text
interrupt_common:
    pusha                   /* saves every general-purpose register */
    push %ds
    push %es
    push %fs
    push %gs

    /* A program can put anything in these, so don't rely on them. */
    mov $KERNEL_DATA_SELECTOR, %eax
    mov %eax, %ds
    mov %eax, %es
    cld

    mov %esp, %ebx          /* pusha saved ebx, and C code won't change it */
    and $-16, %esp          /* the ABI wants a 16-byte aligned stack */
    sub $12, %esp
    push %ebx               /* argument: pointer to struct interrupt_frame */
    call interrupt_handler
    mov %ebx, %esp

    pop %gs
    pop %fs
    pop %es
    pop %ds
    popa
    add $8, %esp            /* drop the interrupt number and error code */
    iret
