#include "tasks.h"

#include <stddef.h>

#include "heap.h"
#include "interrupts.h"
#include "pages.h"
#include "paging.h"
#include "panic.h"
#include "timer.h"
#include "tss.h"

#define STACK_PAGES 4

/* The distance between stacks. What a stack doesn't use stays unmapped. */
#define STACK_SPACING 0x10000u

enum task_state {
    READY,
    SLEEPING,
    WAITING,
};

struct task {
    uint32_t        id;
    int             slot;
    const char     *name;
    void          (*run)(void);
    enum task_state state;
    uint32_t        wake_at;        /* the tick to wake up at, if SLEEPING */
    const void     *event;          /* what it waits for, if WAITING */
    bool            has_limit;      /* and it also wakes up at that tick */
    uint32_t        cpu_ticks;
    bool            should_stop;
    bool            wakes_to_stop;  /* it's fine to end this wait early */
    struct process *process;        /* NULL unless it runs a program */
    const uint32_t *window;         /* and this is the program's memory */
    uint32_t       *stack_pointer;  /* where it left off, if it isn't running */
};

/* From boot.S. The idle task keeps using the stack that the kernel began with. */
extern const char boot_stack_guard[];

/* From switch.S. */
void switch_stack(uint32_t **old_pointer, uint32_t *new_pointer);

/* The idle task runs when no other task is ready. It's always in slot 0. */
static struct task  idle;
static struct task *tasks[MAX_TASKS];
static struct task *current;
static struct task *finished;
static uint32_t     next_id = 1;

static uint32_t stack_top(int slot)
{
    return STACKS_START + ((uint32_t)slot + 1) * STACK_SPACING;
}

static uint32_t stack_bottom(int slot)
{
    return stack_top(slot) - STACK_PAGES * PAGE_SIZE;
}

void tasks_init(void)
{
    idle.id   = next_id++;
    idle.name = "idle";
    tasks[0]  = &idle;
    current   = &idle;
}

static void destroy(struct task *task)
{
    for (uint32_t page = stack_bottom(task->slot);
         page < stack_top(task->slot); page += PAGE_SIZE)
        page_free(paging_unmap(page));
    kfree(task);
}

/* A task can't free the stack it is standing on, so the next one does it. */
static void destroy_finished(void)
{
    if (finished) {
        tasks[finished->slot] = NULL;
        destroy(finished);
        finished = NULL;
    }
}

/* Takes turns, starting from the slot after the current one. */
static struct task *next_task(void)
{
    for (int i = 1; i <= MAX_TASKS; i++) {
        struct task *task = tasks[(current->slot + i) % MAX_TASKS];

        if (task && task != &idle && task != finished && task->state == READY)
            return task;
    }
    return &idle;
}

/* Call this with interrupts off. It returns when it's our turn again. */
void task_switch(void)
{
    struct task *previous = current;

    current = next_task();
    if (current != previous) {
        paging_set_window(current->window);
        tss_set_kernel_stack(stack_top(current->slot));
        switch_stack(&previous->stack_pointer, current->stack_pointer);
        destroy_finished();
    }
}

/* Where a new task begins, straight out of switch_stack. */
static void start(void)
{
    destroy_finished();
    __asm__ volatile("sti");
    current->run();
    task_exit();
}

static int find_empty_slot(void)
{
    for (int slot = 0; slot < MAX_TASKS; slot++)
        if (!tasks[slot])
            return slot;
    return -1;
}

static struct task *create(struct process *process, const char *name,
                           void (*run)(void))
{
    int          slot = find_empty_slot();
    struct task *task = slot < 0 ? NULL : kmalloc(sizeof(*task));

    if (!task)
        return NULL;
    if (!paging_has_room(STACK_PAGES)) {
        kfree(task);
        return NULL;
    }

    for (uint32_t page = stack_bottom(slot); page < stack_top(slot);
         page += PAGE_SIZE)
        paging_map(page, page_alloc());

    /* This is what switch_stack expects to find on a stack. */
    uint32_t *stack = (uint32_t *)stack_top(slot);

    *--stack = 0;                   /* start never returns to this */
    *--stack = (uint32_t)start;
    *--stack = 0;                   /* ebp, ebx, esi, edi */
    *--stack = 0;
    *--stack = 0;
    *--stack = 0;

    *task = (struct task){
        .id            = next_id++,
        .slot          = slot,
        .name          = name,
        .run           = run,
        .state         = READY,
        .process       = process,
        .stack_pointer = stack,
    };
    tasks[slot] = task;
    return task;
}

uint32_t task_create_for(struct process *process, const char *name,
                         void (*run)(void))
{
    uint32_t     flags = disable_interrupts();
    struct task *task  = create(process, name, run);
    uint32_t     id    = task ? task->id : 0;

    restore_interrupts(flags);
    return id;
}

uint32_t task_create(const char *name, void (*run)(void))
{
    return task_create_for(NULL, name, run);
}

struct process *task_process(void)
{
    return current->process;
}

static struct task *find(uint32_t id)
{
    for (int slot = 0; slot < MAX_TASKS; slot++)
        if (tasks[slot] && tasks[slot]->id == id)
            return tasks[slot];
    return NULL;
}

void task_ask_to_stop(uint32_t id)
{
    uint32_t     flags = disable_interrupts();
    struct task *task  = find(id);

    if (task) {
        task->should_stop = true;
        if (task->wakes_to_stop)
            task->state = READY;
    }
    restore_interrupts(flags);
}

bool task_should_stop(void)
{
    return current->should_stop;
}

void task_set_window(const uint32_t *window)
{
    uint32_t flags = disable_interrupts();

    current->window = window;
    paging_set_window(window);
    restore_interrupts(flags);
}

void task_exit(void)
{
    disable_interrupts();
    if (current == &idle)
        panic("The idle task can't end.");

    finished = current;
    task_switch();
    __builtin_unreachable();
}

/* Someone has to be ready at all times, and that's what the idle task is for. */
static void stop_running(enum task_state state, bool or_stop)
{
    if (current == &idle)
        panic("The idle task can't wait.");
    if (or_stop && current->should_stop)
        return;
    current->wakes_to_stop = or_stop;
    current->state         = state;
    task_switch();
}

static void sleep(uint32_t milliseconds, bool or_stop)
{
    uint32_t flags = disable_interrupts();

    current->wake_at = timer_after(milliseconds);
    stop_running(SLEEPING, or_stop);
    restore_interrupts(flags);
}

void task_sleep(uint32_t milliseconds)
{
    sleep(milliseconds, false);
}

void task_sleep_or_stop(uint32_t milliseconds)
{
    sleep(milliseconds, true);
}

void task_wait(const void *event)
{
    current->event     = event;
    current->has_limit = false;
    stop_running(WAITING, false);
}

void task_wait_or_stop(const void *event)
{
    current->event     = event;
    current->has_limit = false;
    stop_running(WAITING, true);
}

void task_wait_until_or_stop(const void *event, uint32_t tick)
{
    current->event     = event;
    current->has_limit = true;
    current->wake_at   = tick;
    stop_running(WAITING, true);
}

void task_notify(const void *event)
{
    uint32_t flags = disable_interrupts();

    for (int slot = 0; slot < MAX_TASKS; slot++) {
        struct task *task = tasks[slot];

        if (task && task->state == WAITING && task->event == event)
            task->state = READY;
    }
    restore_interrupts(flags);
}

static bool wakes_by_itself(const struct task *task)
{
    return task->state == SLEEPING ||
           (task->state == WAITING && task->has_limit);
}

void tasks_tick(void)
{
    current->cpu_ticks++;

    for (int slot = 0; slot < MAX_TASKS; slot++) {
        struct task *task = tasks[slot];

        if (task && wakes_by_itself(task) && timer_reached(task->wake_at))
            task->state = READY;
    }
}

const char *task_name(void)
{
    return current && current != &idle ? current->name : NULL;
}

bool is_past_stack(uint32_t address)
{
    if (!current || current == &idle)
        return address - (uint32_t)boot_stack_guard < PAGE_SIZE;

    return address < stack_bottom(current->slot) &&
           address >= stack_top(current->slot) - STACK_SPACING;
}

bool task_get_info(int slot, struct task_info *info)
{
    static const char *const states[] = {
        [READY]    = "ready",
        [SLEEPING] = "sleeping",
        [WAITING]  = "waiting",
    };

    uint32_t     flags = disable_interrupts();
    struct task *task  = tasks[slot];
    size_t       length;

    if (task) {
        /* A copy, because the task and its name could be gone any moment. */
        for (length = 0; task->name[length] && length < TASK_NAME_SIZE - 1;
             length++)
            info->name[length] = task->name[length];
        info->name[length] = '\0';
        info->state     = task == current ? "running" : states[task->state];
        info->cpu_ticks = task->cpu_ticks;
    }

    restore_interrupts(flags);
    return task != NULL;
}
