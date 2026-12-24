#include "shell.h"

#include <stddef.h>
#include <stdint.h>

#include "keyboard.h"
#include "pages.h"
#include "string.h"
#include "vga.h"

#define LINE_SIZE  128  /* including the 0 at the end */
#define NAME_WIDTH 8

struct command {
    const char *name;
    const char *description;
    void (*run)(void);
};

static void help(void);
static void mem(void);

/* To add a command, write its function and list it here. */
static const struct command commands[] = {
    { "help",  "Show this list",              help },
    { "clear", "Clear the screen",            clear_screen },
    { "mem",   "Show how much RAM is in use", mem },
};

#define COMMAND_COUNT (sizeof(commands) / sizeof(commands[0]))

/* Pads with spaces so that whatever comes next lines up. */
static void print_padded(const char *s, int width)
{
    for (; *s; s++, width--)
        put_char(*s);
    for (; width > 0; width--)
        put_char(' ');
}

static void help(void)
{
    for (size_t i = 0; i < COMMAND_COUNT; i++) {
        print_padded(commands[i].name, NAME_WIDTH);
        print(commands[i].description);
        print("\n");
    }
}

static void print_pages(const char *label, uint32_t pages)
{
    print(label);
    print_dec(pages);
    print(" pages (");
    print_dec(pages * (PAGE_SIZE / 1024));
    print(" KB)\n");
}

static void mem(void)
{
    uint32_t total = pages_total_count();
    uint32_t free  = pages_free_count();

    print_pages("Total: ", total);
    print_pages("Used: ", total - free);
    print_pages("Free: ", free);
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

static void run_command(const char *name)
{
    if (*name == '\0')
        return;

    for (size_t i = 0; i < COMMAND_COUNT; i++) {
        if (strcmp(name, commands[i].name) == 0) {
            commands[i].run();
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
