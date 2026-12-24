#ifndef LOCK_H
#define LOCK_H

#include <stdint.h>

/*
 * Lets one task at a time use something. The others sleep until it's their
 * turn, and being asked to stop doesn't change that. So don't let a program
 * end while it holds a lock.
 *
 * It works like the numbers you take in a shop. Without them, a task that comes
 * back right away would always be faster than the ones that have to wake up.
 */
struct lock {
    uint32_t next;      /* the number for whoever comes next */
    uint32_t serving;   /* the number whose turn it is */
};

void lock_take(struct lock *lock);
void lock_release(struct lock *lock);

#endif
