#ifndef TASKS_H
#define TASKS_H

#include <stdbool.h>
#include <stdint.h>

/* Including the idle task. */
#define MAX_TASKS 16

/* Turns the code that calls this into the idle task. Needs the heap. */
void tasks_init(void);

/*
 * Starts a task that calls run, and ends when run returns. Returns its ID, or
 * 0 if there are too many tasks or not enough memory.
 */
uint32_t task_create(const char *name, void (*run)(void));

/*
 * Ends a task wherever it happens to be, without freeing what it got from
 * kmalloc. Returns false if there is no such task or if it's the idle task.
 */
bool task_stop(uint32_t id);

bool task_exists(uint32_t id);

/* Ends the current task. */
_Noreturn void task_exit(void);

/*
 * A gentler way to end a task: it has to notice by itself. The functions below
 * that end in _or_stop return early after this, so check task_should_stop.
 */
void task_ask_to_stop(uint32_t id);
bool task_should_stop(void);

/* Gives the current task the memory of a program, or NULL to take it away. */
void task_set_window(const uint32_t *window);

/* Lets other tasks run for at least this long. */
void task_sleep(uint32_t milliseconds);
void task_sleep_or_stop(uint32_t milliseconds);

/*
 * Waits until something calls task_notify with the same address. Turn
 * interrupts off before checking whether waiting is needed. They're still off
 * when this returns.
 */
void task_wait(const void *event);
void task_wait_or_stop(const void *event);
void task_notify(const void *event);

/* For the interrupt handler: counts time, and moves on to the next task. */
void tasks_tick(void);
void task_switch(void);

/* NULL in the idle task, which includes everything that runs during boot. */
const char *task_name(void);

/* Whether this is in the unmapped gap below the current task's stack. */
bool is_past_stack(uint32_t address);

struct task_info {
    const char *name;
    const char *state;
    uint32_t    cpu_ticks;
};

/* Returns false if this slot, from 0 to MAX_TASKS - 1, is empty. */
bool task_get_info(int slot, struct task_info *info);

#endif
