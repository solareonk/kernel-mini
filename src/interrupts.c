#include "interrupts.h"

#include "keyboard.h"
#include "pic.h"

/* Called from interrupt_entry.S. Returning resumes the interrupted code. */
void interrupt_handler(const struct interrupt_frame *frame)
{
    if (frame->vector < EXCEPTION_COUNT) {
        handle_exception(frame);
        return;
    }

    /*
     * The keyboard is the only line we enable. Anything else is the PIC
     * reporting an interrupt that went away, and those must not be answered.
     */
    if (frame->vector == IRQ_BASE + KEYBOARD_IRQ) {
        keyboard_interrupt();
        pic_end_of_interrupt(KEYBOARD_IRQ);
    }
}
