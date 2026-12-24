#ifndef TIMER_H
#define TIMER_H

#include <stdbool.h>
#include <stdint.h>

#define TIMER_IRQ 0

#define TICKS_PER_SECOND 100
#define MS_PER_TICK (1000 / TICKS_PER_SECOND)

void timer_init(void);

/* Called on every tick. */
void timer_interrupt(void);

/* Ticks since timer_init. Starts over at 0 after about 497 days. */
uint32_t timer_ticks(void);

/* Whole seconds since timer_init. */
uint32_t timer_seconds(void);

/*
 * For waiting: the tick by which at least this much time will have passed, and
 * whether it's here yet.
 */
uint32_t timer_after(uint32_t milliseconds);
bool timer_reached(uint32_t tick);

#endif
