#ifndef DIALOG_H
#define DIALOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * The bottom row of a program that uses the whole screen. It's a bar that shows
 * which keys there are, unless there is something to say or to ask.
 */
#define DIALOG_ROW 23

/* What to show when there's nothing else. */
void dialog_set_keys(const char *keys);

/* Shows the three together until the next key. Only the name can get cut off. */
void dialog_say(uint8_t color, const char *before, const char *name,
                const char *after);

/*
 * Shows everything that was drawn, with the cursor in this place. Ends the
 * program if it runs in the background, without a screen.
 */
void dialog_show(int cursor_row, int cursor_column);

/* The same with the bottom row, and then waits for a key. */
int dialog_read_key(int cursor_row, int cursor_column);

/* Asks something that takes one key to answer, and returns that key. */
int dialog_ask(const char *before, const char *name, const char *after);

/*
 * Asks for a line of text. What was already there can be used again with Enter,
 * or typed over. Returns false if the answer is Escape or nothing at all, and
 * then the text stays the way it was. The size can be NAME_SIZE at most.
 */
bool dialog_read_text(const char *question, char *text, size_t size);

/*
 * How often Ctrl+C was pressed without any other key in between. The kernel
 * ends the program at the third.
 */
int dialog_interrupts(void);

#endif
