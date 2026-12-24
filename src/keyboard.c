#include "keyboard.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "interrupts.h"
#include "io.h"
#include "keys.h"
#include "pic.h"
#include "process.h"
#include "tasks.h"
#include "timer.h"

#define DATA_PORT   0x60
#define STATUS_PORT 0x64

#define STATUS_DATA_READY 0x01

/* Scancodes, which are the numbers that the keyboard uses. */
#define CODE_EXTENDED    0xE0   /* prefix for arrows, Delete, and the like */
#define CODE_RELEASED    0x80   /* set in the code when a key is let go */
#define CODE_CONTROL     0x1D   /* the right one has CODE_EXTENDED in front */
#define CODE_C           0x2E
#define CODE_LEFT_SHIFT  0x2A
#define CODE_RIGHT_SHIFT 0x36
#define CODE_CAPS_LOCK   0x3A

/*
 * US layout, indexed by scancode. The keyboard reports key positions, so
 * turning those into characters is up to us. 0 means nothing to print.
 */
static const char normal_keys[] =
    "\0\x1B" "1234567890-=\b\t" "qwertyuiop[]\n\0" "asdfghjkl;'`\0"
    "\\zxcvbnm,./\0*\0 ";
static const char shifted_keys[] =
    "\0\x1B" "!@#$%^&*()_+\b\t" "QWERTYUIOP{}\n\0" "ASDFGHJKL:\"~\0"
    "|ZXCVBNM<>?\0*\0 ";

/* The ones that come after CODE_EXTENDED. */
static const uint16_t extended_keys[] = {
    [0x47] = KEY_HOME,
    [0x48] = KEY_UP,
    [0x49] = KEY_PAGE_UP,
    [0x4B] = KEY_LEFT,
    [0x4D] = KEY_RIGHT,
    [0x4F] = KEY_END,
    [0x50] = KEY_DOWN,
    [0x51] = KEY_PAGE_DOWN,
    [0x53] = KEY_DELETE,
};

#define EXTENDED_COUNT (sizeof(extended_keys) / sizeof(extended_keys[0]))

static bool left_control;
static bool right_control;
static bool left_shift;
static bool right_shift;
static bool caps_lock;
static bool caps_lock_held;
static bool extended;

/* The last key that was pressed, for as long as it stays down. */
static uint8_t held_code;

/* How often Ctrl+C was pressed without any other key in between. */
static int control_c_count;

/*
 * Typed keys wait here until someone reads them. Only touch this with
 * interrupts off.
 */
#define BUFFER_SIZE 128

static uint16_t buffer[BUFFER_SIZE];
static size_t   head;       /* where the next key goes */
static size_t   tail;       /* the first key that nobody has read yet */

/* What a task that waits for a key is waiting for. */
#define KEY_TYPED ((const void *)buffer)

static void buffer_put(int key)
{
    size_t next = (head + 1) % BUFFER_SIZE;

    if (next == tail)
        return;     /* full, so the key is dropped */
    buffer[head] = (uint16_t)key;
    head = next;
    task_notify(KEY_TYPED);
}

void keyboard_init(void)
{
    /* A leftover key would keep the controller from sending new interrupts. */
    while (inb(STATUS_PORT) & STATUS_DATA_READY)
        inb(DATA_PORT);

    pic_enable(KEYBOARD_IRQ);
}

/*
 * Normally this ends the program in front. If that one reads single keys, it
 * gets to decide for itself, but three times in a row always leads back to the
 * shell.
 */
static void press_control_c(void)
{
    control_c_count++;
    if (control_c_count < 3 && process_reads_keys()) {
        buffer_put(KEY_CONTROL('c'));
        return;
    }
    if (process_interrupt(control_c_count >= 3))
        tail = head;    /* what's still here was meant for that program */
}

static void press(int key)
{
    control_c_count = 0;
    buffer_put(key);
}

/* Handles all the keys that aren't special in some way. */
static void press_code(uint8_t code, bool repeated)
{
    char c         = normal_keys[code];
    bool is_letter = c >= 'a' && c <= 'z';
    bool shift     = left_shift || right_shift;

    if (left_control || right_control) {
        if (is_letter && code != CODE_C)
            press(KEY_CONTROL(c));
        else if (is_letter && !repeated)
            press_control_c();
        return;
    }

    if (is_letter)
        shift ^= caps_lock;     /* caps lock only affects letters */
    if (shift)
        c = shifted_keys[code];
    if (c)
        press(c);
}

static void handle(uint8_t scancode)
{
    if (scancode == CODE_EXTENDED) {
        extended = true;
        return;
    }

    bool    pressed = !(scancode & CODE_RELEASED);
    uint8_t code    = scancode & ~CODE_RELEASED;

    if (extended) {
        extended = false;
        if (code == CODE_CONTROL)
            right_control = pressed;
        else if (pressed && code < EXTENDED_COUNT && extended_keys[code])
            press(extended_keys[code]);
        return;
    }

    switch (code) {
    case CODE_CONTROL:
        left_control = pressed;
        return;
    case CODE_LEFT_SHIFT:
        left_shift = pressed;
        return;
    case CODE_RIGHT_SHIFT:
        right_shift = pressed;
        return;
    case CODE_CAPS_LOCK:
        /* Holding the key down repeats it, which shouldn't toggle it again. */
        if (pressed && !caps_lock_held)
            caps_lock = !caps_lock;
        caps_lock_held = pressed;
        return;
    }

    if (!pressed) {
        if (code == held_code)
            held_code = 0;
        return;
    }

    bool repeated = code == held_code;

    held_code = code;
    if (code < sizeof(normal_keys))
        press_code(code, repeated);
}

void keyboard_interrupt(void)
{
    handle(inb(DATA_PORT));
}

static bool has_key(void)
{
    return head != tail && process_is_in_front();
}

/* Returns 0 if there is nothing to take. */
static int take_key(void)
{
    if (!has_key() || task_should_stop())
        return 0;

    int key = buffer[tail];

    tail = (tail + 1) % BUFFER_SIZE;
    return key;
}

int keyboard_read_key(void)
{
    /*
     * Check with interrupts off, or a key could arrive right after the check
     * and we'd sleep through it.
     */
    uint32_t flags = disable_interrupts();

    while (!has_key() && !task_should_stop())
        task_wait_or_stop(KEY_TYPED);

    int key = take_key();

    restore_interrupts(flags);
    return key;
}

int keyboard_wait_key(uint32_t milliseconds)
{
    uint32_t flags = disable_interrupts();
    uint32_t end   = timer_after(milliseconds);

    while (milliseconds > 0 && !has_key() && !task_should_stop() &&
           !timer_reached(end))
        task_wait_until_or_stop(KEY_TYPED, end);

    int key = take_key();

    restore_interrupts(flags);
    return key;
}
