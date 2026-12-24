#ifndef TSS_H
#define TSS_H

#include <stdint.h>

/* Tells the CPU where to find a good stack when it needs one. Needs paging. */
void tss_init(void);

/* The stack for interrupts that arrive in user mode. */
void tss_set_kernel_stack(uint32_t top);

#endif
