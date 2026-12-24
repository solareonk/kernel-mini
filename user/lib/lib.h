#ifndef LIB_H
#define LIB_H

#include <stddef.h>
#include <stdint.h>

/*
 * Everything a program can do. There is no other library, and floating-point
 * numbers don't work.
 *
 * A program starts in main. It gets what was typed after its name, which is an
 * empty string if there was nothing. Returning ends the program, and anything
 * other than 0 means that something went wrong.
 */
int main(const char *arguments);

void print(const char *text);
void print_number(int number);

/* Waits for a line to be typed, and returns its length. */
size_t read_line(char *line, size_t size);

void sleep(uint32_t milliseconds);

/* Milliseconds since the kernel started. */
uint32_t uptime(void);

_Noreturn void exit(int code);

/* Returns 0 if the strings are the same. */
int strcmp(const char *a, const char *b);

/* The functions above use this. The numbers are in src/syscall_numbers.h. */
uint32_t system_call(uint32_t number, uint32_t a, uint32_t b);

#endif
