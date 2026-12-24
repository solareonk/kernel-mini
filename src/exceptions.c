#include <stdint.h>

#include "vga.h"

#define BREAKPOINT 3

/* What the stack holds when exception_entry.S calls us, lowest address first. */
struct exception_frame {
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;    /* pushed by pusha */
    uint32_t vector, error_code;                        /* pushed by the stub */
    uint32_t eip, cs, eflags;                           /* pushed by the CPU */
};

static const char *const names[32] = {
    [0]  = "Divide error",
    [1]  = "Debug",
    [2]  = "Non-maskable interrupt",
    [3]  = "Breakpoint",
    [4]  = "Overflow",
    [5]  = "Bound range exceeded",
    [6]  = "Invalid opcode",
    [7]  = "Device not available",
    [8]  = "Double fault",
    [10] = "Invalid TSS",
    [11] = "Segment not present",
    [12] = "Stack segment fault",
    [13] = "General protection fault",
    [14] = "Page fault",
    [16] = "x87 floating-point error",
    [17] = "Alignment check",
    [18] = "Machine check",
    [19] = "SIMD floating-point error",
    [20] = "Virtualization exception",
    [21] = "Control protection exception",
};

/* Called from exception_entry.S. Returning resumes the interrupted code. */
void exception_handler(const struct exception_frame *frame)
{
    if (frame->vector == BREAKPOINT) {
        print("Caught a breakpoint. Returning to ");
        print_hex(frame->eip);
        print(".\n");
        return;
    }

    const char *name = names[frame->vector];

    set_color(VGA_LIGHT_RED, VGA_BLACK);
    print("\nCPU exception ");
    print_dec(frame->vector);
    print(": ");
    print(name ? name : "Reserved");
    print("\nEIP ");
    print_hex(frame->eip);
    print(", error code ");
    print_hex(frame->error_code);
    print("\nThe kernel can't continue. Halting the CPU.\n");

    for (;;)
        __asm__ volatile("cli; hlt");
}
