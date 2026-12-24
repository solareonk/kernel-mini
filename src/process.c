#include "process.h"

#include "elf.h"
#include "heap.h"
#include "pages.h"
#include "string.h"
#include "tasks.h"
#include "vga.h"
#include "window.h"

#define ARGUMENTS_SIZE 256

#define CR0_NO_FPU 0x4

/* From user_mode.S. */
_Noreturn void enter_user_mode(uint32_t start, uint32_t stack);

/* The program in front, or NULL if the shell has the screen to itself. */
static struct process *front;

/*
 * Switching tasks doesn't save the floating-point registers, so two programs
 * would get in each other's way. This makes using them an error instead.
 */
void process_init(void)
{
    uint32_t cr0;

    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    __asm__ volatile("mov %0, %%cr0" : : "r"(cr0 | CR0_NO_FPU));
}

static size_t copy_text(char *to, const char *from, size_t size)
{
    size_t length = 0;

    while (from[length] && length < size - 1) {
        to[length] = from[length];
        length++;
    }
    to[length] = '\0';
    return length;
}

/* Makes it look like somebody called the program with one argument. */
static bool add_stack(struct process *process, const char *arguments)
{
    char *page = NULL;

    for (uint32_t address = USER_STACK_BOTTOM; address < WINDOW_END;
         address += PAGE_SIZE) {
        page = window_add_page(process->window, address, true);
        if (!page)
            return false;
    }

    /* The page we have now is the last one, where the stack begins. */
    uint32_t  text  = PAGE_SIZE - ARGUMENTS_SIZE;
    uint32_t  top   = text - 16;        /* the ABI wants this to be aligned */
    uint32_t *stack = (uint32_t *)(page + top);

    copy_text(page + text, arguments, ARGUMENTS_SIZE);
    stack[0]  = WINDOW_END - PAGE_SIZE + text;
    stack[-1] = 0;                      /* where to return to: nowhere */

    process->stack = WINDOW_END - PAGE_SIZE + top - sizeof(*stack);
    return true;
}

static enum process_error load(struct process *process, const char *arguments,
                               const void *file, size_t size)
{
    switch (elf_load(file, size, process->window, &process->start)) {
    case ELF_INVALID:
        return PROCESS_INVALID;
    case ELF_NO_MEMORY:
        return PROCESS_NO_MEMORY;
    case ELF_OK:
        break;
    }
    return add_stack(process, arguments) ? PROCESS_OK : PROCESS_NO_MEMORY;
}

/* Shows something in the program's own place on the bottom line. */
static void show(const struct process *process, const char *text)
{
    /* The last column stays empty, to keep the places apart. */
    char   status[PROCESS_PLACE_WIDTH];
    size_t length = copy_text(status, process->name, sizeof(status));

    length += copy_text(status + length, ": ", sizeof(status) - length);
    copy_text(status + length, text, sizeof(status) - length);
    show_status((size_t)process->place * PROCESS_PLACE_WIDTH,
                PROCESS_PLACE_WIDTH, status);
}

static void enter(void)
{
    const struct process *process = task_process();

    task_set_window(process->window);
    enter_user_mode(process->start, process->stack);
}

static bool start_task(struct process *process)
{
    uint32_t flags = disable_interrupts();

    process->task = task_create_for(process, process->name, enter);
    if (process->task) {
        process->running = true;
        if (process->place == PROCESS_FRONT)
            front = process;
        else
            show(process, "running");
    }

    restore_interrupts(flags);
    return process->task != 0;
}

enum process_error process_start(const char *name, const char *arguments,
                                 const void *file, size_t size, int place,
                                 struct process **result)
{
    struct process *process = kmalloc(sizeof(*process));
    uint32_t       *window  = process ? window_create() : NULL;

    if (!window) {
        kfree(process);
        return PROCESS_NO_MEMORY;
    }

    *process = (struct process){ .place = place, .window = window };
    copy_text(process->name, name, sizeof(process->name));

    enum process_error error = load(process, arguments, file, size);

    if (error == PROCESS_OK && !start_task(process))
        error = PROCESS_NO_MEMORY;
    if (error != PROCESS_OK) {
        window_destroy(window);
        kfree(process);
        return error;
    }
    *result = process;
    return PROCESS_OK;
}

void process_wait(struct process *process)
{
    uint32_t flags = disable_interrupts();

    while (process->running)
        task_wait(process);
    restore_interrupts(flags);
}

void process_free(struct process *process)
{
    if (process->place != PROCESS_FRONT)
        clear_status((size_t)process->place * PROCESS_PLACE_WIDTH,
                     PROCESS_PLACE_WIDTH);
    kfree(process);
}

void process_stop(struct process *process)
{
    /* If it just ended, there is no task with this ID any more. */
    task_ask_to_stop(process->task);
}

void process_interrupt(void)
{
    if (front)
        process_stop(front);
}

void process_end(struct process_ending ending)
{
    struct process *process = task_process();

    task_set_window(NULL);
    window_destroy(process->window);
    if (process->place != PROCESS_FRONT)
        show(process, ending.result == PROCESS_ENDED     ? "ended"
                      : ending.result == PROCESS_STOPPED ? "stopped"
                                                         : "crashed");

    /* Whoever waits for this may free the process as soon as we're gone. */
    disable_interrupts();
    if (front == process)
        front = NULL;
    process->ending  = ending;
    process->running = false;
    task_notify(process);
    task_exit();
}

bool process_can_use(uint32_t address, uint32_t size, bool writing)
{
    return window_allows(task_process()->window, address, size, writing);
}

/* Remembers as much of a line as fits, and shows it once it's complete. */
static void print_in_background(struct process *process, char c)
{
    if (c == '\n') {
        process->line[process->length] = '\0';
        if (process->length > 0)
            show(process, process->line);
        process->length = 0;
    } else if (c != '\r' && process->length < sizeof(process->line) - 1) {
        if (c == '\t')
            c = ' ';
        process->line[process->length++] = c >= ' ' && c < 127 ? c : '?';
    }
}

void process_print(const char *text, size_t size)
{
    struct process *process = task_process();

    if (process->place == PROCESS_FRONT)
        print_text(text, size);
    else
        for (size_t i = 0; i < size; i++)
            print_in_background(process, text[i]);
}

bool process_has_keyboard(void)
{
    return task_process() == front;
}
