#include "text.h"

#include "lib.h"

bool append(char *to, size_t size, const char *text)
{
    size_t length = strlen(to);

    while (*text && length + 1 < size)
        to[length++] = *text++;
    to[length] = '\0';
    return !*text;
}

void append_number(char *to, size_t size, size_t number)
{
    char  digits[24];
    char *start = digits + sizeof(digits) - 1;

    *start = '\0';
    do {
        *--start = (char)('0' + number % 10);
        number /= 10;
    } while (number > 0);
    append(to, size, start);
}

void append_end(char *to, size_t size, const char *text, size_t width)
{
    size_t length = strlen(text);

    if (length > width && width > 3) {
        append(to, size, "...");
        text += length - (width - 3);
    }
    append(to, size, text);
}

char to_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}
