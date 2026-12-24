#ifndef PROCESS_H
#define PROCESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "interrupts.h"
#include "vga.h"

#define PROCESS_NAME_SIZE 128

/*
 * One program can run in front, where it has the screen and the keyboard. If it
 * runs another one, that one is in front until it ends. The others are in the
 * background, with a place on the bottom line each.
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
    struct process       *parent;       /* the program that waits for this one */
    char                  name[PROCESS_NAME_SIZE];
    int                   place;        /* or PROCESS_FRONT */
    uint32_t              task;
    uint32_t             *window;
    uint32_t              start;
    uint32_t              stack;
    char                  line[PROCESS_PLACE_WIDTH];  /* what it's printing */
    size_t                length;
    bool                  reads_keys;   /* and not whole lines */
    volatile bool         running;
    struct process_ending ending;       /* once it isn't running any more */
};

enum process_error {
    PROCESS_OK,
    PROCESS_INVALID,        /* the file isn't a program */
    PROCESS_NO_MEMORY,
    PROCESS_TOO_LATE,       /* whoever wanted this has been asked to stop */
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

/*
 * For Ctrl+C: the same for the program in front, or for all that are waiting
 * behind it too. Returns false if there isn't one.
 */
bool process_interrupt(bool all);

/* Whether the program in front wants to know about every single key. */
bool process_reads_keys(void);

/*
 * The rest is about the program that the current task runs. It can only end
 * where the kernel isn't in the middle of something, like holding a lock.
 */
_Noreturn void process_end(struct process_ending ending);

/* Whether the program may use this memory itself. */
bool process_can_use(uint32_t address, uint32_t size, bool writing);

void process_print(const char *text, size_t size);

void process_set_reads_keys(bool reads_keys);

/*
 * Whether the current task has the screen and the keyboard. That can also be
 * the shell.
 */
bool process_is_in_front(void);

#endif
