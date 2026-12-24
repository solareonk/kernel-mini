#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

#define TIMER_IRQ 0

void timer_init(void);

/* Called on every tick. */
void timer_interrupt(void);

/* Whole seconds since timer_init. */
uint32_t timer_seconds(void);

#endif
