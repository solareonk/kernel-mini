#include "programs.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "string.h"
#include "tasks.h"
#include "timer.h"
#include "vga.h"

/* Each program gets its own part of the bottom line. */
#define STATUS_WIDTH 26

#define NAME_WIDTH 10

struct program {
    const char *name;
    const char *description;
    void      (*run)(void);
};

static void clock(void);
static void primes(void);

enum { CLOCK, PRIMES, PROGRAM_COUNT };

static const struct program programs[PROGRAM_COUNT] = {
    [CLOCK]  = { "clock",  "Show the uptime on the bottom line",     clock },
    [PRIMES] = { "primes", "Look for prime numbers without a break", primes },
};

/* 0 if it was never started. The task may have ended since. */
static uint32_t task_ids[PROGRAM_COUNT];

/* These add to the text at end, and return where it ends now. */
static char *add(char *end, const char *text)
{
    while (*text)
        *end++ = *text++;
    *end = '\0';
    return end;
}

static char *add_dec(char *end, uint32_t value)
{
    if (value >= 10)
        end = add_dec(end, value / 10);
    *end++ = (char)('0' + value % 10);
    *end   = '\0';
    return end;
}

static void clock(void)
{
    for (;;) {
        uint32_t seconds = timer_seconds();
        char     text[40];
        char    *end = add(text, "clock: ");

        end = add_dec(end, seconds / 3600);
        end = add(end, "h ");
        end = add_dec(end, seconds / 60 % 60);
        end = add(end, "m ");
        end = add_dec(end, seconds % 60);
        add(end, "s");
        show_status(CLOCK * STATUS_WIDTH, STATUS_WIDTH, text);

        task_sleep(100);
    }
}

static bool is_prime(uint32_t n)
{
    for (uint32_t divisor = 2; divisor <= n / divisor; divisor++)
        if (n % divisor == 0)
            return false;
    return n >= 2;
}

/* Never sleeps, so everything else only runs because the timer steps in. */
static void primes(void)
{
    uint32_t shown_at = timer_ticks();

    for (uint32_t n = 2;; n++) {
        if (!is_prime(n) || timer_ticks() - shown_at < TICKS_PER_SECOND / 10)
            continue;

        char text[40];

        add_dec(add(text, "primes: "), n);
        show_status(PRIMES * STATUS_WIDTH, STATUS_WIDTH, text);
        shown_at = timer_ticks();
    }
}

void programs_list(void)
{
    for (int i = 0; i < PROGRAM_COUNT; i++) {
        print_padded(programs[i].name, NAME_WIDTH);
        print(programs[i].description);
        print("\n");
    }
}

/* Returns -1 and says so if there is no such program. */
static int find(const char *name)
{
    for (int i = 0; i < PROGRAM_COUNT; i++)
        if (strcmp(name, programs[i].name) == 0)
            return i;

    print("Unknown program: ");
    print(name);
    print(". Type start for a list.\n");
    return -1;
}

void program_start(const char *name)
{
    int i = find(name);

    if (i < 0)
        return;
    if (task_exists(task_ids[i])) {
        print(name);
        print(" is already running.\n");
        return;
    }

    task_ids[i] = task_create(programs[i].name, programs[i].run);
    print(task_ids[i] ? "Started " : "Not enough memory to start ");
    print(name);
    print(".\n");
}

void program_stop(const char *name)
{
    int i = find(name);

    if (i < 0)
        return;
    if (!task_stop(task_ids[i])) {
        print(name);
        print(" isn't running.\n");
        return;
    }

    clear_status((size_t)i * STATUS_WIDTH, STATUS_WIDTH);
    print("Stopped ");
    print(name);
    print(".\n");
}
