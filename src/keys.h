#ifndef KEYS_H
#define KEYS_H

/*
 * What keyboard_read_key returns, and read_key in a program. Most keys are just
 * a character, like 'a' or '\n'. Control and a letter is a number below 32.
 */
#define KEY_CONTROL(letter) ((letter) & 0x1F)
#define KEY_ESCAPE          0x1B

enum {
    KEY_UP = 0x100,     /* the ones that don't fit in a character */
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_HOME,
    KEY_END,
    KEY_PAGE_UP,
    KEY_PAGE_DOWN,
    KEY_DELETE,
};

#endif
