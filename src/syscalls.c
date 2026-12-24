#include "syscalls.h"

#include <stdbool.h>
#include <stddef.h>

#include "fat.h"
#include "input.h"
#include "pages.h"
#include "process.h"
#include "string.h"
#include "syscall_numbers.h"
#include "tasks.h"
#include "timer.h"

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
    if (size == 0)
        return 0;

    read_line(line, size < sizeof(line) ? size : sizeof(line));
    while (line[length])
        length++;
    memcpy((void *)address, line, length + 1);
    return length;
}

#define FAILED ((uint32_t)-1)

/* Only the program knows how long a path is, so look at one page at a time. */
static const char *check_path(uint32_t address)
{
    const char *path = (const char *)address;

    check(address, 1, false);
    while (*path) {
        path++;
        if ((uint32_t)path % PAGE_SIZE == 0)
            check((uint32_t)path, 1, false);
    }
    return (const char *)address;
}

/*
 * The checks come first, because a program that ends while it's using the disk
 * would keep it from everyone else.
 */
static uint32_t read_file(uint32_t path, uint32_t address, uint32_t size)
{
    const char *name = check_path(path);
    uint32_t    file_size;

    if (size > 0)
        check(address, size, true);
    if (fat_read(name, (void *)address, size, &file_size) != FAT_OK)
        return FAILED;
    return file_size <= INT32_MAX ? file_size : FAILED;
}

static uint32_t write_file(uint32_t path, uint32_t address, uint32_t size)
{
    const char *name = check_path(path);

    if (size > 0)
        check(address, size, false);
    return fat_write(name, (const void *)address, size) == FAT_OK ? 0 : FAILED;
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
        return fat_delete(check_path(a)) == FAT_OK ? 0 : FAILED;
    default:
        return FAILED;
    }
}

void handle_syscall(struct interrupt_frame *frame)
{
    /* This can take a while, so let the other tasks have their turns. */
    __asm__ volatile("sti");
    frame->eax = run(frame->eax, frame->ebx, frame->ecx, frame->edx);
    __asm__ volatile("cli");
}
