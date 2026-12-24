#include "input.h"

#include "keyboard.h"
#include "vga.h"

void read_line(char *line, size_t size)
{
    size_t length = 0;

    for (;;) {
        char c = keyboard_read_char();

        if (c == '\n' || c == '\0') {
            if (c == '\n')
                put_char(c);
            line[length] = '\0';
            return;
        }
        if (c == '\b') {
            /* Stopping at 0 keeps what was there before from being erased. */
            if (length > 0) {
                length--;
                put_char(c);
            }
        } else if (length < size - 1) {
            line[length++] = c;
            put_char(c);
        }
    }
}
