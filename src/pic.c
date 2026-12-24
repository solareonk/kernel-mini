#include "pic.h"

#include "io.h"

/*
 * Two chained chips, eight lines each, collect hardware interrupts and pass
 * them to the CPU. The second one is wired into line 2 of the first.
 */
#define PIC1_COMMAND 0x20
#define PIC1_DATA    0x21
#define PIC2_COMMAND 0xA0
#define PIC2_DATA    0xA1

#define CASCADE_IRQ  2

#define INIT             0x11
#define MODE_8086        0x01
#define END_OF_INTERRUPT 0x20

/* Old PICs need a moment between commands. Port 0x80 is safe to write to. */
static void send(uint16_t port, uint8_t value)
{
    outb(port, value);
    outb(0x80, 0);
}

/*
 * By default IRQs 0-7 use interrupts 8-15, which the CPU also uses for
 * exceptions. Move them out of the way, and keep every line off until a
 * driver asks for it.
 */
void pic_init(void)
{
    send(PIC1_COMMAND, INIT);
    send(PIC2_COMMAND, INIT);
    send(PIC1_DATA, IRQ_BASE);
    send(PIC2_DATA, IRQ_BASE + 8);
    send(PIC1_DATA, 1 << CASCADE_IRQ);
    send(PIC2_DATA, CASCADE_IRQ);
    send(PIC1_DATA, MODE_8086);
    send(PIC2_DATA, MODE_8086);

    send(PIC1_DATA, 0xFF);
    send(PIC2_DATA, 0xFF);
}

/* Handles IRQs 0-7. The second PIC would need its cascade line opened too. */
void pic_enable(int irq)
{
    outb(PIC1_DATA, inb(PIC1_DATA) & ~(1 << irq));
}

/* Until it hears this, the PIC holds back further interrupts. */
void pic_end_of_interrupt(int irq)
{
    if (irq >= 8)
        outb(PIC2_COMMAND, END_OF_INTERRUPT);
    outb(PIC1_COMMAND, END_OF_INTERRUPT);
}
