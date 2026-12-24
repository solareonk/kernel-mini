#ifndef SYSCALLS_H
#define SYSCALLS_H

#include "interrupts.h"

/* Does what the program in this frame asks for, and stores the answer there. */
void handle_syscall(struct interrupt_frame *frame);

#endif
