#ifndef INTERRUPTS_H
#define INTERRUPTS_H

#include <stdbool.h>
#include <stdint.h>

#define EXCEPTION_COUNT 32

#define BREAKPOINT   3
#define DOUBLE_FAULT 8
#define PAGE_FAULT   14

#define EFLAGS_INTERRUPTS 0x200

/* What the stack holds in interrupt_entry.S, lowest address first. */
struct interrupt_frame {
    uint32_t gs, fs, es, ds;
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;    /* pushed by pusha */
    uint32_t vector, error_code;                        /* pushed by the stub */
    uint32_t eip, cs, eflags;                           /* pushed by the CPU */
};

/* Whether a program was running, and not the kernel. */
static inline bool is_from_user(const struct interrupt_frame *frame)
{
    return (frame->cs & 3) == 3;
}

void handle_exception(const struct interrupt_frame *frame);

/* What is worth knowing about an exception that nobody could handle. */
struct crash {
    uint32_t vector;
    uint32_t eip;
    uint32_t error_code;
    uint32_t address;       /* what it tried to use, if it's a page fault */
};

/* Prints what happened and where. The task can be NULL. */
void report_crash(const struct crash *crash, const char *task);

/* The address that caused the last page fault. */
uint32_t page_fault_address(void);

/*
 * Keeps interrupts away from data that they or another task could be using.
 * Restoring puts things back as they were, so these pairs can be nested.
 */
static inline uint32_t disable_interrupts(void)
{
    uint32_t flags;

    __asm__ volatile("pushf; pop %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static inline void restore_interrupts(uint32_t flags)
{
    if (flags & EFLAGS_INTERRUPTS)
        __asm__ volatile("sti" : : : "memory");
}

#endif
