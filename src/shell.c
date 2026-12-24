#include "shell.h"

#include <stddef.h>
#include <stdint.h>

#include "heap.h"
#include "keyboard.h"
#include "pages.h"
#include "power.h"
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
    void (*run)(const char *arguments);  /* what was typed after the name */
};

static void help(const char *arguments);
static void clear(const char *arguments);
static void echo(const char *arguments);
static void mem(const char *arguments);
static void uptime(const char *arguments);
static void tasks(const char *arguments);
static void start(const char *arguments);
static void stop(const char *arguments);
static void reboot(const char *arguments);
static void shutdown(const char *arguments);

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
    { "reboot",   "Restart the computer",                      reboot },
    { "shutdown", "Turn the computer off",                     shutdown },
};

#define COMMAND_COUNT (sizeof(commands) / sizeof(commands[0]))

static void help(const char *arguments)
{
    (void)arguments;

    for (size_t i = 0; i < COMMAND_COUNT; i++) {
        print_padded(commands[i].name, NAME_WIDTH);
        print(commands[i].description);
        print("\n");
    }
}

static void clear(const char *arguments)
{
    (void)arguments;

    clear_screen();
}

static void echo(const char *arguments)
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

static void mem(const char *arguments)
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

static void uptime(const char *arguments)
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

static void tasks(const char *arguments)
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

static void start(const char *arguments)
{
    if (*arguments)
        program_start(arguments);
    else
        programs_list();
}

static void stop(const char *arguments)
{
    if (*arguments)
        program_stop(arguments);
    else
        programs_list();
}

static void reboot(const char *arguments)
{
    (void)arguments;

    power_reboot();
}

static void shutdown(const char *arguments)
{
    (void)arguments;

    power_off();
}

/* Shows what is typed until Enter is pressed. Extra characters are ignored. */
static void read_line(char *line)
{
    size_t length = 0;

    for (;;) {
        char c = keyboard_read_char();

        if (c == '\n') {
            put_char(c);
            line[length] = '\0';
            return;
        }
        if (c == '\b') {
            /* Stopping at 0 keeps the prompt from being erased. */
            if (length > 0) {
                length--;
                put_char(c);
            }
        } else if (length < LINE_SIZE - 1) {
            line[length++] = c;
            put_char(c);
        }
    }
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
    const char *name = line;

    if (*name == '\0')
        return;

    while (*line && *line != ' ')
        line++;
    if (*line == ' ')
        *line++ = '\0';
    while (*line == ' ')
        line++;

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
        read_line(line);

        set_color(VGA_LIGHT_GREY, VGA_BLACK);
        run_command(trim(line));
    }
}
