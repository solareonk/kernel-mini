#include "keyboard.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "interrupts.h"
#include "io.h"
#include "pic.h"
#include "process.h"
#include "tasks.h"

#define DATA_PORT   0x60
#define STATUS_PORT 0x64

#define STATUS_DATA_READY 0x01

#define KEY_EXTENDED    0xE0    /* prefix for arrows, Delete, and the like */
#define KEY_RELEASED    0x80    /* set in the code when a key is let go */
#define KEY_CONTROL     0x1D    /* the right one has KEY_EXTENDED in front */
#define KEY_C           0x2E
#define KEY_LEFT_SHIFT  0x2A
#define KEY_RIGHT_SHIFT 0x36
#define KEY_CAPS_LOCK   0x3A

/*
 * US layout, indexed by scancode. The keyboard reports key positions, so
 * turning those into characters is up to us. 0 means nothing to print.
 */
static const char normal_keys[] =
    "\0\0" "1234567890-=\b\0" "qwertyuiop[]\n\0" "asdfghjkl;'`\0"
    "\\zxcvbnm,./\0*\0 ";
static const char shifted_keys[] =
    "\0\0" "!@#$%^&*()_+\b\0" "QWERTYUIOP{}\n\0" "ASDFGHJKL:\"~\0"
    "|ZXCVBNM<>?\0*\0 ";

static bool left_control;
static bool right_control;
static bool left_shift;
static bool right_shift;
static bool caps_lock;
static bool caps_lock_held;
static bool extended;

/*
 * Typed characters wait here until someone reads them. The interrupt handler
 * only moves head and the reader only moves tail.
 */
#define BUFFER_SIZE 128

static volatile char   buffer[BUFFER_SIZE];
static volatile size_t head;
static volatile size_t tail;

/* What a task that waits for a key is waiting for. */
#define KEY_TYPED ((const void *)buffer)

static void buffer_put(char c)
{
    size_t next = (head + 1) % BUFFER_SIZE;

    if (next == tail)
        return;     /* full, so the key is dropped */
    buffer[head] = c;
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

void keyboard_interrupt(void)
{
    uint8_t scancode = inb(DATA_PORT);

    if (scancode == KEY_EXTENDED) {
        extended = true;
        return;
    }

    bool    pressed = !(scancode & KEY_RELEASED);
    uint8_t key     = scancode & ~KEY_RELEASED;

    if (extended) {
        extended = false;
        if (key == KEY_CONTROL)
            right_control = pressed;
        return;
    }

    switch (key) {
    case KEY_CONTROL:
        left_control = pressed;
        return;
    case KEY_LEFT_SHIFT:
        left_shift = pressed;
        return;
    case KEY_RIGHT_SHIFT:
        right_shift = pressed;
        return;
    case KEY_CAPS_LOCK:
        /* Holding the key down repeats it, which shouldn't toggle it again. */
        if (pressed && !caps_lock_held)
            caps_lock = !caps_lock;
        caps_lock_held = pressed;
        return;
    }

    if (!pressed || key >= sizeof(normal_keys))
        return;
    if (left_control || right_control) {
        if (key == KEY_C)
            process_interrupt();
        return;
    }

    char c = normal_keys[key];
    bool shift = left_shift || right_shift;

    if (c >= 'a' && c <= 'z')
        shift ^= caps_lock;     /* caps lock only affects letters */
    if (shift)
        c = shifted_keys[key];
    if (c)
        buffer_put(c);
}

char keyboard_read_char(void)
{
    /*
     * Check with interrupts off, or a key could arrive right after the check
     * and we'd sleep through it.
     */
    uint32_t flags = disable_interrupts();

    while ((head == tail || !process_has_keyboard()) && !task_should_stop())
        task_wait_or_stop(KEY_TYPED);

    char c = '\0';

    if (!task_should_stop()) {
        c    = buffer[tail];
        tail = (tail + 1) % BUFFER_SIZE;
    }

    restore_interrupts(flags);
    return c;
}
