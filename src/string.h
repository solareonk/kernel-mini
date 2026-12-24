#ifndef STRING_H
#define STRING_H

#include <stddef.h>

void *memset(void *destination, int value, size_t count);
void *memcpy(void *destination, const void *source, size_t count);

/* Returns 0 if the strings are the same. */
int strcmp(const char *a, const char *b);

#endif
