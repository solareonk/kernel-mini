#ifndef INPUT_H
#define INPUT_H

#include <stddef.h>

/*
 * Lets the user type a line and edit it with backspace. What doesn't fit is
 * ignored. The line ends early if the task is asked to stop.
 */
void read_line(char *line, size_t size);

/*
 * Cuts the first word off a line, and moves the line on to the next one. Quotes
 * keep a word with spaces together. If there is no word, it's empty.
 */
char *take_word(char **line);

#endif
