#include "shell.h"

#include <stddef.h>
#include <stdint.h>

#include "files.h"
#include "heap.h"
#include "input.h"
#include "pages.h"
#include "power.h"
#include "process.h"
#include "programs.h"
#include "string.h"
#include "tasks.h"
#include "timer.h"
#include "vga.h"

#define LINE_SIZE  128  /* including the 0 at the end */
#define NAME_WIDTH 10

struct command {
    const char *name;
    const char *description;
    void (*run)(char *arguments);  /* what was typed after the name */
};

static void help(char *arguments);
static void clear(char *arguments);
static void echo(char *arguments);
static void mem(char *arguments);
static void uptime(char *arguments);
static void tasks(char *arguments);
static void start(char *arguments);
static void stop(char *arguments);
static void run(char *arguments);
static void reboot(char *arguments);
static void shutdown(char *arguments);

/* To add a command, write its function and list it here. */
static const struct command commands[] = {
    { "help",     "Show this list",                            help },
    { "clear",    "Clear the screen",                          clear },
    { "echo",     "Print the text after it",                   echo },
    { "mem",      "Show how much RAM is in use",               mem },
    { "uptime",   "Show how long the kernel has been running", uptime },
    { "tasks",    "List what is running",                      tasks },
    { "start",    "Start a program in the background",         start },
    { "stop",     "Stop a program",                            stop },
    { "ls",       "List the files in a folder",                files_ls },
    { "cat",      "Show a text file",                          files_cat },
    { "run",      "Run a program from the disk",               run },
    { "reboot",   "Restart the computer",                      reboot },
    { "shutdown", "Turn the computer off",                     shutdown },
};

#define COMMAND_COUNT (sizeof(commands) / sizeof(commands[0]))

static void help(char *arguments)
{
    (void)arguments;

    for (size_t i = 0; i < COMMAND_COUNT; i++) {
        print_padded(commands[i].name, NAME_WIDTH);
        print(commands[i].description);
        print("\n");
    }
}

static void clear(char *arguments)
{
    (void)arguments;

    clear_screen();
}

static void echo(char *arguments)
{
    print(arguments);
    print("\n");
}

static void print_pages(const char *label, uint32_t pages)
{
    print(label);
    print_dec(pages);
    print(" pages (");
    print_dec(pages * (PAGE_SIZE / 1024));
    print(" KB)\n");
}

static void mem(char *arguments)
{
    (void)arguments;

    uint32_t total = pages_total_count();
    uint32_t free  = pages_free_count();

    print_pages("Total: ", total);
    print_pages("Used: ", total - free);
    print_pages("Free: ", free);
    print("Heap: ");
    print_dec(heap_used());
    print(" bytes in use\n");
}

static void uptime(char *arguments)
{
    (void)arguments;

    uint32_t seconds = timer_seconds();

    print("Up for ");
    print_dec(seconds / 3600);
    print("h ");
    print_dec(seconds / 60 % 60);
    print("m ");
    print_dec(seconds % 60);
    print("s.\n");
}

static void tasks(char *arguments)
{
    (void)arguments;

    print("Name      State     CPU time\n");
    for (int slot = 0; slot < MAX_TASKS; slot++) {
        struct task_info info;

        if (!task_get_info(slot, &info))
            continue;

        print_padded(info.name, 10);
        print_padded(info.state, 10);
        print_dec(info.cpu_ticks / TICKS_PER_SECOND);
        print(".");
        print_dec(info.cpu_ticks % TICKS_PER_SECOND / 10);
        print_dec(info.cpu_ticks % 10);
        print("s\n");
    }
}

static void start(char *arguments)
{
    if (*arguments)
        program_start(arguments);
    else
        programs_list();
}

static void stop(char *arguments)
{
    if (*arguments)
        program_stop(arguments);
    else
        programs_list();
}

static void show_result(const char *name, enum process_result result,
                        int exit_code)
{
    set_color(VGA_LIGHT_GREY, VGA_BLACK);
    finish_line();

    switch (result) {
    case PROCESS_ENDED:
        if (exit_code != 0) {
            print(name);
            print(exit_code < 0 ? " ended with code -" : " ended with code ");
            print_dec(exit_code < 0 ? -(uint32_t)exit_code : (uint32_t)exit_code);
            print(".\n");
        }
        break;
    case PROCESS_CRASHED:
        print("Stopped ");
        print(name);
        print(". Everything else keeps running.\n");
        break;
    case PROCESS_INTERRUPTED:
        print("Stopped ");
        print(name);
        print(".\n");
        break;
    case PROCESS_INVALID:
        print(name);
        print(" isn't a program this kernel can run.\n");
        break;
    case PROCESS_NO_MEMORY:
        print("There isn't enough memory to run ");
        print(name);
        print(".\n");
        break;
    }
}

static void run(char *arguments)
{
    /* The first word is the program, and the rest is for the program. */
    const char *name = take_word(&arguments);
    uint32_t    size;

    if (*name == '\0') {
        print("run needs the name of a program.\n");
        return;
    }

    void *contents = files_load(name, &size);

    if (!contents)
        return;

    int                 exit_code;
    enum process_result result = process_run(name, arguments, contents, size,
                                             &exit_code);

    kfree(contents);
    show_result(name, result, exit_code);
}

static void reboot(char *arguments)
{
    (void)arguments;

    power_reboot();
}

static void shutdown(char *arguments)
{
    (void)arguments;

    power_off();
}

/* Cuts off the spaces at both ends. Changes the line it is given. */
static char *trim(char *line)
{
    while (*line == ' ')
        line++;

    char *end = line;

    for (char *c = line; *c; c++)
        if (*c != ' ')
            end = c + 1;
    *end = '\0';
    return line;
}

/* Splits the line after the first word: "echo hi" becomes "echo" and "hi". */
static void run_command(char *line)
{
    const char *name = take_word(&line);

    if (*name == '\0')
        return;

    for (size_t i = 0; i < COMMAND_COUNT; i++) {
        if (strcmp(name, commands[i].name) == 0) {
            commands[i].run(line);
            return;
        }
    }

    print("Unknown command: ");
    print(name);
    print(". Type help for a list.\n");
}

void shell_run(void)
{
    char line[LINE_SIZE];

    for (;;) {
        set_color(VGA_WHITE, VGA_BLACK);
        print("> ");
        read_line(line, sizeof(line));

        set_color(VGA_LIGHT_GREY, VGA_BLACK);
        run_command(trim(line));
    }
}
