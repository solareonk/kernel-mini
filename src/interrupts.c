#include "interrupts.h"

#include "keyboard.h"
#include "pic.h"
#include "process.h"
#include "syscall_numbers.h"
#include "syscalls.h"
#include "tasks.h"
#include "timer.h"

static void handle_irq(int irq)
{
    switch (irq) {
    case TIMER_IRQ:
        timer_interrupt();
        tasks_tick();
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

    /*
     * This has to come last. Other tasks may run for a while before we get
     * back here, and they need interrupts too.
     */
    task_switch();
}

/* Called from interrupt_entry.S. Returning resumes the interrupted code. */
void interrupt_handler(struct interrupt_frame *frame)
{
    if (frame->vector < EXCEPTION_COUNT)
        handle_exception(frame);
    else if (frame->vector == SYSCALL_VECTOR)
        handle_syscall(frame);
    else
        handle_irq((int)frame->vector - IRQ_BASE);

    /* A good moment to stop: the kernel isn't in the middle of anything. */
    if (is_from_user(frame) && task_should_stop())
        process_end((struct process_ending){ .result = PROCESS_STOPPED });
}
