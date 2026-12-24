#ifndef PROCESS_H
#define PROCESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum process_result {
    PROCESS_ENDED,          /* by itself, with an exit code */
    PROCESS_CRASHED,
    PROCESS_INTERRUPTED,    /* with Ctrl+C */
    PROCESS_INVALID,        /* the rest never started */
    PROCESS_NO_MEMORY,
};

void process_init(void);

/*
 * Runs a program in user mode and waits until it's over. There can only be one
 * at a time. The file is only needed until this returns.
 */
enum process_result process_run(const char *name, const char *arguments,
                                const void *file, size_t size, int *exit_code);

/* Ends the program from inside its own task, where nothing gets interrupted. */
_Noreturn void process_end(enum process_result result, int exit_code);

/* Makes the program end as soon as it can. For Ctrl+C. */
void process_interrupt(void);

/* Whether the program may use this memory itself. */
bool process_can_use(uint32_t address, uint32_t size, bool writing);

#endif
