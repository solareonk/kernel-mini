#ifndef INTERRUPTS_H
#define INTERRUPTS_H

#include <stdint.h>

#define EXCEPTION_COUNT 32

/* What the stack holds in interrupt_entry.S, lowest address first. */
struct interrupt_frame {
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;    /* pushed by pusha */
    uint32_t vector, error_code;                        /* pushed by the stub */
    uint32_t eip, cs, eflags;                           /* pushed by the CPU */
};

void handle_exception(const struct interrupt_frame *frame);

#endif
