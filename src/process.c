#include "process.h"

#include "elf.h"
#include "interrupts.h"
#include "pages.h"
#include "string.h"
#include "tasks.h"
#include "window.h"

#define NAME_SIZE      32
#define ARGUMENTS_SIZE 256

#define CR0_NO_FPU 0x4

/* From user_mode.S. */
_Noreturn void enter_user_mode(uint32_t start, uint32_t stack);

static struct {
    char                name[NAME_SIZE];
    uint32_t           *window;
    uint32_t            start;
    uint32_t            stack;
    uint32_t            task;
    volatile bool       running;
    enum process_result result;
    int                 exit_code;
} process;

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
static bool add_stack(const char *arguments)
{
    char *page = NULL;

    for (uint32_t address = USER_STACK_BOTTOM; address < WINDOW_END;
         address += PAGE_SIZE) {
        page = window_add_page(process.window, address, true);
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

    process.stack = WINDOW_END - PAGE_SIZE + top - sizeof(*stack);
    return true;
}

static void enter(void)
{
    task_set_window(process.window);
    enter_user_mode(process.start, process.stack);
}

static enum process_result load(const char *arguments, const void *file,
                                size_t size)
{
    switch (elf_load(file, size, process.window, &process.start)) {
    case ELF_INVALID:
        return PROCESS_INVALID;
    case ELF_NO_MEMORY:
        return PROCESS_NO_MEMORY;
    case ELF_OK:
        break;
    }
    return add_stack(arguments) ? PROCESS_ENDED : PROCESS_NO_MEMORY;
}

static enum process_result start_and_wait(void)
{
    uint32_t flags = disable_interrupts();

    process.task = task_create(process.name, enter);
    if (process.task) {
        process.running = true;
        while (process.running)
            task_wait(&process);
    }

    restore_interrupts(flags);
    return process.task ? process.result : PROCESS_NO_MEMORY;
}

enum process_result process_run(const char *name, const char *arguments,
                                const void *file, size_t size, int *exit_code)
{
    copy_text(process.name, name, sizeof(process.name));
    process.window = window_create();
    if (!process.window)
        return PROCESS_NO_MEMORY;

    enum process_result result = load(arguments, file, size);

    if (result == PROCESS_ENDED)
        result = start_and_wait();

    window_destroy(process.window);
    *exit_code = process.exit_code;
    return result;
}

void process_end(enum process_result result, int exit_code)
{
    disable_interrupts();

    /* Whoever is waiting in process_run frees the window after this. */
    task_set_window(NULL);
    process.result    = result;
    process.exit_code = exit_code;
    process.running   = false;
    task_notify(&process);
    task_exit();
}

void process_interrupt(void)
{
    if (process.running)
        task_ask_to_stop(process.task);
}

bool process_can_use(uint32_t address, uint32_t size, bool writing)
{
    return window_allows(process.window, address, size, writing);
}
