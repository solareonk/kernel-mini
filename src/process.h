#ifndef PROCESS_H
#define PROCESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "interrupts.h"
#include "vga.h"

#define PROCESS_NAME_SIZE 128

/*
 * One program can run in front, where it has the screen and the keyboard. The
 * others are in the background, with a place on the bottom line each.
 */
#define PROCESS_PLACES 4
#define PROCESS_FRONT  (-1)

#define PROCESS_PLACE_WIDTH (VGA_WIDTH / PROCESS_PLACES)

enum process_result {
    PROCESS_ENDED,          /* by itself, with an exit code */
    PROCESS_CRASHED,
    PROCESS_BAD_ADDRESS,    /* gave the kernel an address it can't use itself */
    PROCESS_STOPPED,        /* by the stop command or Ctrl+C */
};

/* Only one of the last three means something. It depends on the result. */
struct process_ending {
    enum process_result result;
    int                 exit_code;
    uint32_t            address;
    struct crash        crash;
};

/* Only for reading, outside of process.c. */
struct process {
    char                  name[PROCESS_NAME_SIZE];
    int                   place;        /* or PROCESS_FRONT */
    uint32_t              task;
    uint32_t             *window;
    uint32_t              start;
    uint32_t              stack;
    char                  line[PROCESS_PLACE_WIDTH];  /* what it's printing */
    size_t                length;
    volatile bool         running;
    struct process_ending ending;       /* once it isn't running any more */
};

enum process_error {
    PROCESS_OK,
    PROCESS_INVALID,        /* the file isn't a program */
    PROCESS_NO_MEMORY,
};

void process_init(void);

/* Starts a program in user mode. The file is only needed until this returns. */
enum process_error process_start(const char *name, const char *arguments,
                                 const void *file, size_t size, int place,
                                 struct process **process);

/* Waits until a program has ended. After that, somebody has to free it. */
void process_wait(struct process *process);
void process_free(struct process *process);

/* Makes a program end as soon as it can. */
void process_stop(struct process *process);

/* The same for the program in front, if there is one. For Ctrl+C. */
void process_interrupt(void);

/*
 * The rest is about the program that the current task runs. It can only end
 * where the kernel isn't in the middle of something, like holding a lock.
 */
_Noreturn void process_end(struct process_ending ending);

/* Whether the program may use this memory itself. */
bool process_can_use(uint32_t address, uint32_t size, bool writing);

void process_print(const char *text, size_t size);

/* Whether keys are for the current task, which can also be the shell. */
bool process_has_keyboard(void);

#endif
