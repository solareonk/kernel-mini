#ifndef HEAP_H
#define HEAP_H

#include <stddef.h>

/* Returns memory with old data in it, or NULL if there isn't enough. */
void *kmalloc(size_t size);

/* Takes back memory that came from kmalloc. Does nothing with NULL. */
void kfree(void *address);

/* Bytes in use right now. */
size_t heap_used(void);

#endif
