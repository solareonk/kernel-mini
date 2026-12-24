#include "syscalls.h"

#include <stdbool.h>
#include <stddef.h>

#include "input.h"
#include "process.h"
#include "string.h"
#include "syscall_numbers.h"
#include "tasks.h"
#include "timer.h"
#include "vga.h"

#define LINE_SIZE 128

/* A program could ask us to read or change the kernel's memory for it. */
static void check(uint32_t address, uint32_t size, bool writing)
{
    if (process_can_use(address, size, writing))
        return;

    finish_line();
    set_color(VGA_LIGHT_RED, VGA_BLACK);
    print(task_name());
    print(" gave the kernel a bad address: ");
    print_hex(address);
    print(".\n");
    process_end(PROCESS_CRASHED, 0);
}

static void write(uint32_t address, uint32_t size)
{
    const char *text = (const char *)address;

    check(address, size, false);

    /* In small parts, so that Ctrl+C doesn't have to wait for all of it. */
    while (size > 0 && !task_should_stop()) {
        size_t part = size < LINE_SIZE ? size : LINE_SIZE;

        print_text(text, part);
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

static uint32_t run(uint32_t number, uint32_t a, uint32_t b)
{
    switch (number) {
    case SYSCALL_EXIT:
        process_end(PROCESS_ENDED, (int)a);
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
    default:
        return (uint32_t)-1;
    }
}

void handle_syscall(struct interrupt_frame *frame)
{
    /* This can take a while, so let the other tasks have their turns. */
    __asm__ volatile("sti");
    frame->eax = run(frame->eax, frame->ebx, frame->ecx);
    __asm__ volatile("cli");
}
