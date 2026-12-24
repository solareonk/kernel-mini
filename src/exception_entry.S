/*
 * The CPU doesn't say which exception it is raising, so each one gets its own
 * stub that pushes its number. Some exceptions also push an error code; the
 * others push a 0 here so the stack always looks the same to the C handler.
 */
.macro exception vector, has_error_code=0
    .section .rodata
    .long exception_\vector

    .section .text
exception_\vector:
    .if \has_error_code == 0
    push $0
    .endif
    push $\vector
    jmp exception_common
.endm

.section .rodata
.align 4
.global exception_stubs
exception_stubs:

exception 0
exception 1
exception 2
exception 3
exception 4
exception 5
exception 6
exception 7
exception 8, has_error_code=1
exception 9
exception 10, has_error_code=1
exception 11, has_error_code=1
exception 12, has_error_code=1
exception 13, has_error_code=1
exception 14, has_error_code=1
exception 15
exception 16
exception 17, has_error_code=1
exception 18
exception 19
exception 20
exception 21, has_error_code=1
exception 22
exception 23
exception 24
exception 25
exception 26
exception 27
exception 28
exception 29, has_error_code=1
exception 30, has_error_code=1
exception 31

.section .text
exception_common:
    pusha                   /* saves every general-purpose register */
    cld

    mov %esp, %ebx          /* pusha saved ebx, and C code won't change it */
    and $-16, %esp          /* the ABI wants a 16-byte aligned stack */
    sub $12, %esp
    push %ebx               /* argument: pointer to struct exception_frame */
    call exception_handler
    mov %ebx, %esp

    popa
    add $8, %esp            /* drop the exception number and error code */
    iret
