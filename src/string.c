#include "string.h"

/*
 * GCC may turn an ordinary loop into a call to memset, even in a kernel. A
 * loop in here could end up calling itself, so let the CPU do the repeating.
 */
void *memset(void *destination, int value, size_t count)
{
    void *next = destination;

    __asm__ volatile("rep stosb" : "+D"(next), "+c"(count) : "a"(value) : "memory");
    return destination;
}
