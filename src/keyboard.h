#ifndef KEYBOARD_H
#define KEYBOARD_H

#define KEYBOARD_IRQ 1

void keyboard_init(void);

/* Called on every key press and release. */
void keyboard_interrupt(void);

/* Sleeps until a key is typed. Needs interrupts to be enabled. */
char keyboard_read_char(void);

#endif
