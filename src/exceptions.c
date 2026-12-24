#include "interrupts.h"
#include "pages.h"
#include "panic.h"
#include "vga.h"

#define BREAKPOINT 3
#define PAGE_FAULT 14

/* Bits in the error code of a page fault. */
#define FAULT_PAGE_PRESENT 0x1
#define FAULT_WRITE        0x2

static const char *const names[EXCEPTION_COUNT] = {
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

static void explain_page_fault(const struct interrupt_frame *frame)
{
    uint32_t address;

    /* The CPU leaves the address that couldn't be used in CR2. */
    __asm__ volatile("mov %%cr2, %0" : "=r"(address));

    if (frame->error_code & FAULT_WRITE)
        print("Tried to write to ");
    else if (address == frame->eip)
        print("Tried to run code at ");
    else
        print("Tried to read ");
    print_hex(address);

    if (frame->error_code & FAULT_PAGE_PRESENT)
        print(", which is read-only.");
    else
        print(", which isn't mapped.");

    /* Page 0 is never mapped. A struct field at NULL is a bit above 0. */
    if (address < PAGE_SIZE)
        print(" Probably a null pointer.");
    print("\n");
}

void handle_exception(const struct interrupt_frame *frame)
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
    print("\n");
    if (frame->vector == PAGE_FAULT)
        explain_page_fault(frame);
    stop_kernel();
}
