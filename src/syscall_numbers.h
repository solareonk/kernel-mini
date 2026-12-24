#ifndef SYSCALL_NUMBERS_H
#define SYSCALL_NUMBERS_H

/*
 * How a program asks the kernel for something: the number goes in EAX, the
 * arguments in EBX, ECX, and EDX, and then it triggers this interrupt. The
 * answer comes back in EAX, and is -1 if there is no such number.
 */
#define SYSCALL_VECTOR 0x80

#define SYSCALL_EXIT      0     /* exit code */
#define SYSCALL_WRITE     1     /* address, size */
#define SYSCALL_READ_LINE 2     /* address, size; returns the length */
#define SYSCALL_SLEEP     3     /* milliseconds */
#define SYSCALL_UPTIME    4     /* returns milliseconds */

/* These return one of the last two if it didn't work. */
#define SYSCALL_READ_FILE   5   /* path, address, size; returns the file's size */
#define SYSCALL_WRITE_FILE  6   /* path, address, size */
#define SYSCALL_DELETE_FILE 7   /* path */
#define SYSCALL_LIST_FILES  8   /* path, address, size; returns the list's size */
#define SYSCALL_NOT_FOUND   (-1)
#define SYSCALL_FAILED      (-2)

/* Only for the program in front. Others get -1, or wait until they're stopped. */
#define SYSCALL_RUN         9   /* path, arguments; returns the exit code */
#define SYSCALL_READ_KEY    10  /* returns the key, see keys.h */
#define SYSCALL_SHOW_SCREEN 11  /* address of 80x24 cells, cursor */
#define SYSCALL_WAIT_KEY    12  /* milliseconds; returns the key, or 0 */

#endif
