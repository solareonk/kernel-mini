#include "lib.h"

/* The kernel starts the program here. */
_Noreturn void _start(const char *arguments)
{
    exit(main(arguments));
}

uint32_t system_call(uint32_t number, uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t result;

    __asm__ volatile("int %1"
                     : "=a"(result)
                     : "i"(SYSCALL_VECTOR), "a"(number), "b"(a), "c"(b),
                       "d"(c)
                     : "memory");
    return result;
}

void print(const char *text)
{
    system_call(SYSCALL_WRITE, (uint32_t)text, strlen(text), 0);
}

void print_number(int number)
{
    char     text[12];
    char    *start = text + sizeof(text) - 1;
    uint32_t left  = number < 0 ? -(uint32_t)number : (uint32_t)number;

    /* The last digit is the easiest to find, so work backwards. */
    *start = '\0';
    do {
        *--start = (char)('0' + left % 10);
        left /= 10;
    } while (left > 0);
    if (number < 0)
        *--start = '-';
    print(start);
}

size_t read_line(char *line, size_t size)
{
    return system_call(SYSCALL_READ_LINE, (uint32_t)line, size, 0);
}

int read_key(void)
{
    return (int)system_call(SYSCALL_READ_KEY, 0, 0, 0);
}

int wait_key(uint32_t milliseconds)
{
    return (int)system_call(SYSCALL_WAIT_KEY, milliseconds, 0, 0);
}

void sleep(uint32_t milliseconds)
{
    system_call(SYSCALL_SLEEP, milliseconds, 0, 0);
}

uint32_t uptime(void)
{
    return system_call(SYSCALL_UPTIME, 0, 0, 0);
}

void exit(int code)
{
    system_call(SYSCALL_EXIT, (uint32_t)code, 0, 0);
    __builtin_unreachable();
}

int read_file(const char *path, void *to, size_t size)
{
    return (int)system_call(SYSCALL_READ_FILE, (uint32_t)path, (uint32_t)to,
                            size);
}

int write_file(const char *path, const void *data, size_t size)
{
    return (int)system_call(SYSCALL_WRITE_FILE, (uint32_t)path, (uint32_t)data,
                            size);
}

int delete_file(const char *path)
{
    return (int)system_call(SYSCALL_DELETE_FILE, (uint32_t)path, 0, 0);
}

int list_files(const char *path, char *to, size_t size)
{
    return (int)system_call(SYSCALL_LIST_FILES, (uint32_t)path, (uint32_t)to,
                            size);
}

int run(const char *path, const char *arguments)
{
    return (int)system_call(SYSCALL_RUN, (uint32_t)path, (uint32_t)arguments, 0);
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

size_t strlen(const char *text)
{
    size_t length = 0;

    while (text[length])
        length++;
    return length;
}

void *memmove(void *destination, const void *source, size_t count)
{
    char       *to   = destination;
    const char *from = source;

    if (to <= from)
        return memcpy(destination, source, count);

    /* Back to front, or it would overwrite what it still has to copy. */
    for (size_t i = count; i > 0; i--)
        to[i - 1] = from[i - 1];
    return destination;
}

/* GCC expects these two to exist, even if the program never mentions them. */
void *memset(void *destination, int value, size_t count)
{
    void *next = destination;

    __asm__ volatile("rep stosb" : "+D"(next), "+c"(count) : "a"(value) : "memory");
    return destination;
}

void *memcpy(void *destination, const void *source, size_t count)
{
    void *next = destination;

    __asm__ volatile("rep movsb" : "+D"(next), "+S"(source), "+c"(count) : : "memory");
    return destination;
}
