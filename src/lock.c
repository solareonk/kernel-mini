#include "lock.h"

#include "interrupts.h"
#include "tasks.h"

void lock_take(struct lock *lock)
{
    uint32_t flags  = disable_interrupts();
    uint32_t number = lock->next++;

    while (lock->serving != number)
        task_wait(lock);
    restore_interrupts(flags);
}

void lock_release(struct lock *lock)
{
    uint32_t flags = disable_interrupts();

    lock->serving++;
    task_notify(lock);
    restore_interrupts(flags);
}
