#include "syscalls.h"

#include <stdbool.h>
#include <stddef.h>

#include "fat.h"
#include "input.h"
#include "keyboard.h"
#include "pages.h"
#include "process.h"
#include "programs.h"
#include "string.h"
#include "syscall_numbers.h"
#include "tasks.h"
#include "timer.h"
#include "vga.h"

#define LINE_SIZE 128

/* A program could ask us to read or change the kernel's memory for it. */
static void check(uint32_t address, uint32_t size, bool writing)
{
    if (!process_can_use(address, size, writing))
        process_end((struct process_ending){
            .result  = PROCESS_BAD_ADDRESS,
            .address = address,
        });
}

static void write(uint32_t address, uint32_t size)
{
    const char *text = (const char *)address;

    check(address, size, false);

    /* In small parts, so that Ctrl+C doesn't have to wait for all of it. */
    while (size > 0 && !task_should_stop()) {
        size_t part = size < LINE_SIZE ? size : LINE_SIZE;

        process_print(text, part);
        text += part;
        size -= part;
    }
}

static uint32_t read(uint32_t address, uint32_t size)
{
    char   line[LINE_SIZE];
    size_t length = 0;

    check(address, size, true);
    process_set_reads_keys(false);
    if (size == 0)
        return 0;

    read_line(line, size < sizeof(line) ? size : sizeof(line));
    while (line[length])
        length++;
    memcpy((void *)address, line, length + 1);
    return length;
}

static uint32_t read_key(void)
{
    process_set_reads_keys(true);
    return (uint32_t)keyboard_read_key();
}

static uint32_t wait_key(uint32_t milliseconds)
{
    process_set_reads_keys(true);
    return (uint32_t)keyboard_wait_key(milliseconds);
}

#define NOT_POSSIBLE ((uint32_t)-1)

/* Only the program knows how long a text is, so look at one page at a time. */
static const char *check_text(uint32_t address)
{
    const char *text = (const char *)address;

    check(address, 1, false);
    while (*text) {
        text++;
        if ((uint32_t)text % PAGE_SIZE == 0)
            check((uint32_t)text, 1, false);
    }
    return (const char *)address;
}

/* Turns what happened into the answer that the program gets. */
static uint32_t file_answer(enum fat_result result, uint32_t size)
{
    if (result == FAT_NOT_FOUND || result == FAT_NO_PARENT)
        return (uint32_t)SYSCALL_NOT_FOUND;
    return result == FAT_OK && size <= INT32_MAX ? size
                                                 : (uint32_t)SYSCALL_FAILED;
}

/*
 * The checks come first, because a program that ends while it's using the disk
 * would keep it from everyone else.
 */
static uint32_t read_file(uint32_t path, uint32_t address, uint32_t size)
{
    const char *name      = check_text(path);
    uint32_t    file_size = 0;

    if (size > 0)
        check(address, size, true);

    enum fat_result result = fat_read(name, (void *)address, size, &file_size);

    return file_answer(result, file_size);
}

static uint32_t write_file(uint32_t path, uint32_t address, uint32_t size)
{
    const char *name = check_text(path);

    if (size > 0)
        check(address, size, false);
    return file_answer(fat_write(name, (const void *)address, size), 0);
}

struct list {
    char    *text;
    uint32_t size;
    uint32_t length;    /* can be more than fits */
};

static void add_char(struct list *list, char c)
{
    if (list->length < list->size)
        list->text[list->length] = c;
    list->length++;
}

static void add_file(const struct fat_file *file, void *context)
{
    struct list *list = context;

    if (strcmp(file->name, ".") == 0 || strcmp(file->name, "..") == 0)
        return;
    for (const char *c = file->name; *c; c++)
        add_char(list, *c);
    if (file->is_folder)
        add_char(list, '/');
    add_char(list, '\n');
}

static uint32_t list_files(uint32_t path, uint32_t address, uint32_t size)
{
    const char *name = check_text(path);
    struct list list = { .text = (char *)address, .size = size };

    if (size > 0)
        check(address, size, true);

    enum fat_result result = fat_list(name, add_file, &list);

    if (size > 0)
        list.text[list.length < size ? list.length : size - 1] = '\0';
    return file_answer(result, list.length);
}

static uint32_t run_program(uint32_t path, uint32_t arguments)
{
    const char *name = check_text(path);
    const char *text = check_text(arguments);

    return process_is_in_front() ? (uint32_t)programs_run_for(name, text)
                                 : NOT_POSSIBLE;
}

static uint32_t show_screen(uint32_t address, uint32_t cursor)
{
    check(address, PICTURE_CELLS * sizeof(uint16_t), false);
    if (!process_is_in_front())
        return NOT_POSSIBLE;
    show_picture((const uint16_t *)address, cursor);
    return 0;
}

static uint32_t run(uint32_t number, uint32_t a, uint32_t b, uint32_t c)
{
    switch (number) {
    case SYSCALL_EXIT:
        process_end((struct process_ending){
            .result    = PROCESS_ENDED,
            .exit_code = (int)a,
        });
    case SYSCALL_WRITE:
        write(a, b);
        return 0;
    case SYSCALL_READ_LINE:
        return read(a, b);
    case SYSCALL_SLEEP:
        task_sleep_or_stop(a);
        return 0;
    case SYSCALL_UPTIME:
        return timer_ticks() * MS_PER_TICK;
    case SYSCALL_READ_FILE:
        return read_file(a, b, c);
    case SYSCALL_WRITE_FILE:
        return write_file(a, b, c);
    case SYSCALL_DELETE_FILE:
        return file_answer(fat_delete(check_text(a)), 0);
    case SYSCALL_LIST_FILES:
        return list_files(a, b, c);
    case SYSCALL_RUN:
        return run_program(a, b);
    case SYSCALL_READ_KEY:
        return read_key();
    case SYSCALL_SHOW_SCREEN:
        return show_screen(a, b);
    case SYSCALL_WAIT_KEY:
        return wait_key(a);
    default:
        return NOT_POSSIBLE;
    }
}

void handle_syscall(struct interrupt_frame *frame)
{
    /* This can take a while, so let the other tasks have their turns. */
    __asm__ volatile("sti");
    frame->eax = run(frame->eax, frame->ebx, frame->ecx, frame->edx);
    __asm__ volatile("cli");
}
