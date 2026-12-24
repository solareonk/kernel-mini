#ifndef INPUT_H
#define INPUT_H

#include <stddef.h>

/*
 * Lets the user type a line and edit it with backspace. What doesn't fit is
 * ignored. The line ends early if the task is asked to stop.
 */
void read_line(char *line, size_t size);

#endif
