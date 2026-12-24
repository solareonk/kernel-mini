#ifndef TEXT_H
#define TEXT_H

#include <stdbool.h>
#include <stddef.h>

/*
 * For putting a piece of text together. All of these add to the end of a string
 * in a buffer of this size, and stop when it's full.
 */

/* Returns false if it didn't all fit. */
bool append(char *to, size_t size, const char *text);

void append_number(char *to, size_t size, size_t number);

/* Adds no more than width characters: "..." and the end of a longer text. */
void append_end(char *to, size_t size, const char *text, size_t width);

char to_lower(char c);

#endif
