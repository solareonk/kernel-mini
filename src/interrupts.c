#include "interrupts.h"

#include "keyboard.h"
#include "pic.h"
#include "timer.h"

/* Called from interrupt_entry.S. Returning resumes the interrupted code. */
void interrupt_handler(const struct interrupt_frame *frame)
{
    if (frame->vector < EXCEPTION_COUNT) {
        handle_exception(frame);
        return;
    }

    int irq = (int)frame->vector - IRQ_BASE;

    switch (irq) {
    case TIMER_IRQ:
        timer_interrupt();
        break;
    case KEYBOARD_IRQ:
        keyboard_interrupt();
        break;
    default:
        /*
         * No other line is enabled, so this is the PIC reporting an interrupt
         * that went away. Those must not be answered.
         */
        return;
    }
    pic_end_of_interrupt(irq);
}
