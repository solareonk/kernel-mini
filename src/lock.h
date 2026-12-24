#ifndef LOCK_H
#define LOCK_H

#include <stdbool.h>

/*
 * Lets one task at a time use something. The others sleep until it's their
 * turn, and being asked to stop doesn't change that. So don't let a program
 * end while it holds a lock.
 */
struct lock {
    volatile bool taken;
};

void lock_take(struct lock *lock);
void lock_release(struct lock *lock);

#endif
