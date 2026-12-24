#include "input.h"

#include "keyboard.h"
#include "vga.h"

void read_line(char *line, size_t size)
{
    size_t length = 0;

    show_text();
    for (;;) {
        int key = keyboard_read_key();

        if (key == '\n' || key == 0) {
            if (key == '\n')
                put_char('\n');
            line[length] = '\0';
            return;
        }
        if (key == '\b') {
            /* Stopping at 0 keeps what was there before from being erased. */
            if (length > 0) {
                length--;
                put_char('\b');
            }
        } else if (key >= ' ' && key < 127 && length < size - 1) {
            line[length++] = (char)key;
            put_char((char)key);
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
