#ifndef KEYBOARD_H
#define KEYBOARD_H

#define KEYBOARD_IRQ 1

void keyboard_init(void);

/* Called on every key press and release. */
void keyboard_interrupt(void);

/* Lets other tasks run until a key is typed. Returns 0 if asked to stop. */
char keyboard_read_char(void);

#endif
