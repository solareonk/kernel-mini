#ifndef PANIC_H
#define PANIC_H

/* For bugs and broken hardware: says what went wrong, then stops. */
_Noreturn void panic(const char *reason);

/* The second half of panic, for code that prints its own report. */
_Noreturn void stop_kernel(void);

#endif
