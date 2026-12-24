#ifndef IDT_H
#define IDT_H

#include <stdint.h>

void idt_init(void);

/* Makes an interrupt switch to another TSS, and with that to another stack. */
void idt_set_task_gate(int vector, uint16_t selector);

#endif
