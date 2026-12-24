#include "lock.h"

#include <stdint.h>

#include "interrupts.h"
#include "tasks.h"

void lock_take(struct lock *lock)
{
    uint32_t flags = disable_interrupts();

    while (lock->taken)
        task_wait(lock);
    lock->taken = true;
    restore_interrupts(flags);
}

void lock_release(struct lock *lock)
{
    lock->taken = false;
    task_notify(lock);
}
