#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <stdint.h>

#define KEYBOARD_IRQ 1

void keyboard_init(void);

/* Called on every key press and release. */
void keyboard_interrupt(void);

/*
 * Lets other tasks run until a key is typed. Returns one from keys.h, or 0 if
 * the task is asked to stop.
 */
int keyboard_read_key(void);

/* The same, but also returns 0 if there is no key after this long. */
int keyboard_wait_key(uint32_t milliseconds);

#endif
