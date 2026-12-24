#ifndef SYSCALL_NUMBERS_H
#define SYSCALL_NUMBERS_H

/*
 * How a program asks the kernel for something: the number goes in EAX, the
 * arguments in EBX and ECX, and then it triggers this interrupt. The answer
 * comes back in EAX, and is -1 if there is no such number.
 */
#define SYSCALL_VECTOR 0x80

#define SYSCALL_EXIT      0     /* exit code */
#define SYSCALL_WRITE     1     /* address, size */
#define SYSCALL_READ_LINE 2     /* address, size; returns the length */
#define SYSCALL_SLEEP     3     /* milliseconds */
#define SYSCALL_UPTIME    4     /* returns milliseconds */

#endif
