#include "programs.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "files.h"
#include "heap.h"
#include "input.h"
#include "process.h"
#include "string.h"
#include "vga.h"

/* Only the shell uses this. A program stays here until we've reported it. */
static struct process *background[PROCESS_PLACES];

/* Prints a few pieces of text as one line. */
static void say(const char *before, const char *name, const char *after)
{
    print(before);
    print(name);
    print(after);
    print("\n");
}

static void report_exit_code(const struct process *process)
{
    int      code = process->ending.exit_code;
    uint32_t size = code < 0 ? -(uint32_t)code : (uint32_t)code;

    if (code != 0) {
        print(process->name);
        print(code < 0 ? " ended with code -" : " ended with code ");
        print_dec(size);
        print(".\n");
    } else if (process->place != PROCESS_FRONT) {
        say("", process->name, " has ended.");
    }
}

static void report_bad_address(const struct process *process)
{
    finish_line();
    set_color(VGA_LIGHT_RED, VGA_BLACK);
    print(process->name);
    print(" gave the kernel a bad address: ");
    print_hex(process->ending.address);
    print(".\n");
}

/* Says how a program ended, and frees it. */
static void report(struct process *process)
{
    enum process_result result = process->ending.result;

    if (result == PROCESS_CRASHED)
        report_crash(&process->ending.crash, process->name);
    if (result == PROCESS_BAD_ADDRESS)
        report_bad_address(process);

    set_color(VGA_LIGHT_GREY, VGA_BLACK);
    finish_line();
    if (result == PROCESS_ENDED)
        report_exit_code(process);
    else if (result == PROCESS_STOPPED)
        say("Stopped ", process->name, ".");
    else
        say("Stopped ", process->name, ". Everything else keeps running.");
    process_free(process);
}

void programs_report(void)
{
    for (int place = 0; place < PROCESS_PLACES; place++) {
        struct process *process = background[place];

        if (process && !process->running) {
            background[place] = NULL;
            report(process);
        }
    }
}

/* Starts a program from the disk. If that fails, says why and returns NULL. */
static struct process *start(const char *name, const char *arguments, int place)
{
    uint32_t        size;
    void           *contents = files_load(name, &size);
    struct process *process  = NULL;

    if (!contents)
        return NULL;

    enum process_error error = process_start(name, arguments, contents, size,
                                             place, &process);

    kfree(contents);
    if (error == PROCESS_INVALID)
        say("", name, " isn't a program this kernel can run.");
    else if (error == PROCESS_NO_MEMORY)
        say("There isn't enough memory to run ", name, ".");
    return process;
}

int programs_run_for(const char *name, const char *arguments)
{
    struct process *process = start(name, arguments, PROCESS_FRONT);

    if (!process)
        return -1;
    process_wait(process);

    int code = process->ending.result == PROCESS_ENDED
                   ? process->ending.exit_code : -1;

    report(process);
    return code;
}

void programs_run(char *arguments)
{
    const char *name = take_word(&arguments);

    if (*name == '\0') {
        print("run needs the name of a program.\n");
        return;
    }

    programs_run_for(name, arguments);
}

/* Returns the place of a program, or -1 if it isn't in the background. */
static int find(const char *name)
{
    for (int place = 0; place < PROCESS_PLACES; place++)
        if (background[place] && strcmp(background[place]->name, name) == 0)
            return place;
    return -1;
}

static int find_empty_place(void)
{
    for (int place = 0; place < PROCESS_PLACES; place++)
        if (!background[place])
            return place;
    return -1;
}

void programs_start(char *arguments)
{
    const char *name = take_word(&arguments);

    if (*name == '\0') {
        print("start needs the name of a program.\n");
        return;
    }

    /* One could have ended while we were waiting for this command. */
    programs_report();
    if (find(name) >= 0) {
        say("", name, " is already running.");
        return;
    }

    int place = find_empty_place();

    if (place < 0) {
        print("Only ");
        print_dec(PROCESS_PLACES);
        print(" programs fit in the background. Stop one first.\n");
        return;
    }

    background[place] = start(name, arguments, place);
    if (background[place])
        say("Started ", name, ".");
}

void programs_stop(char *arguments)
{
    const char *name = take_word(&arguments);

    if (*name == '\0') {
        print("stop needs the name of a program.\n");
        return;
    }

    programs_report();

    int place = find(name);

    if (place < 0) {
        say("", name, " isn't running in the background.");
        return;
    }

    struct process *process = background[place];

    process_stop(process);
    process_wait(process);
    background[place] = NULL;
    report(process);
}
