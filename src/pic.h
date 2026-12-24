#ifndef PIC_H
#define PIC_H

/* Hardware interrupts (IRQs) 0-15 arrive as interrupts 32-47. */
#define IRQ_BASE  32
#define IRQ_COUNT 16

void pic_init(void);
void pic_enable(int irq);
void pic_end_of_interrupt(int irq);

#endif
