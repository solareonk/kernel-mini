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

char *take_word(char **line)
{
    char *c   = *line;
    char  end = ' ';

    while (*c == ' ')
        c++;
    if (*c == '"')
        end = *c++;

    char *word = c;

    while (*c && *c != end)
        c++;
    if (*c)
        *c++ = '\0';
    while (*c == ' ')
        c++;
    *line = c;
    return word;
}
