/*
 * void switch_stack(uint32_t **old_pointer, uint32_t *new_pointer)
 *
 * This is all it takes to switch tasks. C code expects a function call to
 * leave these four registers alone, so they go on the old stack. Then we move
 * to the new stack, where another task did the same thing earlier, and return
 * to wherever that task called us from.
 */
.section .text
.global switch_stack
switch_stack:
    mov 4(%esp), %eax
    mov 8(%esp), %edx

    push %ebp
    push %ebx
    push %esi
    push %edi

    mov %esp, (%eax)
    mov %edx, %esp

    pop %edi
    pop %esi
    pop %ebx
    pop %ebp
    ret
