#include "timer.h"

#include "io.h"
#include "pic.h"

#define CHANNEL_0 0x40
#define COMMAND   0x43

/* Channel 0, divisor sent low byte first, interrupt again and again. */
#define PERIODIC 0x34

/*
 * The timer chip counts at a fixed speed and interrupts every time it has
 * counted off the divisor. The odd number dates back to the first IBM PC.
 */
#define CHIP_FREQUENCY 1193182
#define DIVISOR ((CHIP_FREQUENCY + TICKS_PER_SECOND / 2) / TICKS_PER_SECOND)

static volatile uint32_t ticks;

void timer_init(void)
{
    outb(COMMAND, PERIODIC);
    outb(CHANNEL_0, DIVISOR & 0xFF);
    outb(CHANNEL_0, DIVISOR >> 8);

    pic_enable(TIMER_IRQ);
}

void timer_interrupt(void)
{
    ticks++;
}

uint32_t timer_ticks(void)
{
    return ticks;
}

uint32_t timer_seconds(void)
{
    return ticks / TICKS_PER_SECOND;
}

uint32_t timer_after(uint32_t milliseconds)
{
    /* One extra, because part of the current tick is already over. */
    return ticks + milliseconds / MS_PER_TICK +
           (milliseconds % MS_PER_TICK != 0) + 1;
}

bool timer_reached(uint32_t tick)
{
    /* Subtracting first keeps this right when the tick count wraps. */
    return (int32_t)(ticks - tick) >= 0;
}
