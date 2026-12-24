#include "gdt.h"

/*
 * void enter_user_mode(uint32_t start, uint32_t stack)
 *
 * There is no instruction to enter user mode, only one to go back there after
 * an interrupt. So put on the stack what an interrupt would have, and return.
 */
.set INTERRUPTS_ON, 0x202

.section .text
.global enter_user_mode
enter_user_mode:
    cli
    mov 4(%esp), %ecx
    mov 8(%esp), %edx

    mov $USER_DATA_SELECTOR, %eax
    mov %eax, %ds
    mov %eax, %es
    mov %eax, %fs
    mov %eax, %gs

    push %eax               /* stack segment */
    push %edx               /* stack pointer */
    push $INTERRUPTS_ON     /* flags */
    push $USER_CODE_SELECTOR
    push %ecx               /* where to start */

    /* The program has no business knowing what the kernel left in these. */
    xor %eax, %eax
    xor %ebx, %ebx
    xor %ecx, %ecx
    xor %edx, %edx
    xor %esi, %esi
    xor %edi, %edi
    xor %ebp, %ebp
    iret
