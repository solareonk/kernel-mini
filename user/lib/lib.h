#ifndef LIB_H
#define LIB_H

#include <stddef.h>
#include <stdint.h>

#include "../../src/keys.h"
#include "../../src/syscall_numbers.h"

/*
 * Everything a program can do, together with screen.h. There is no other
 * library, and floating-point numbers don't work.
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

/* Waits for a single key, and doesn't show it. See src/keys.h. */
int read_key(void);

/*
 * The same, but gives up after this long and returns 0. That's how a game keeps
 * going while nobody types. With 0 milliseconds it doesn't wait at all.
 */
int wait_key(uint32_t milliseconds);

void sleep(uint32_t milliseconds);

/* Milliseconds since the kernel started. */
uint32_t uptime(void);

/*
 * Files on the disk, by their path, like "notes/todo.txt". All of these return
 * NOT_FOUND if there is no such file or folder, and FAILED if something else
 * went wrong. Both are below 0.
 */
#define NOT_FOUND SYSCALL_NOT_FOUND
#define FAILED    SYSCALL_FAILED

/* Reads as much as fits, and returns the size of the whole file. */
int read_file(const char *path, void *to, size_t size);

/* Creates a file, or replaces what was in it. Returns 0. */
int write_file(const char *path, const void *data, size_t size);

/* Deletes a file or an empty folder. Returns 0. */
int delete_file(const char *path);

/*
 * Lists what is in a folder, with an empty path for the main one. Every name has
 * '\n' after it, and a folder has "/\n". Writes as much of that as fits with a 0
 * after it, and returns the size of the whole list without the 0.
 */
int list_files(const char *path, char *to, size_t size);

/*
 * Runs another program and waits until it's over. If that doesn't go well, the
 * kernel prints what happened. Returns the exit code, or -1 if the program
 * didn't end by itself.
 */
int run(const char *path, const char *arguments);

_Noreturn void exit(int code);

/* Returns 0 if the strings are the same. */
int strcmp(const char *a, const char *b);
size_t strlen(const char *text);

void *memset(void *destination, int value, size_t count);
void *memcpy(void *destination, const void *source, size_t count);

/* The same as memcpy, but the two places can overlap. */
void *memmove(void *destination, const void *source, size_t count);

/* The functions above use this. The numbers are in src/syscall_numbers.h. */
uint32_t system_call(uint32_t number, uint32_t a, uint32_t b, uint32_t c);

#endif
