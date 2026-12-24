#include "interrupts.h"
#include "pages.h"
#include "panic.h"
#include "vga.h"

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

/* From boot.S. This page is never mapped. */
extern const char boot_stack_guard[];

uint32_t page_fault_address(void)
{
    uint32_t address;

    /* The CPU leaves it in CR2. */
    __asm__ volatile("mov %%cr2, %0" : "=r"(address));
    return address;
}

bool is_past_stack(uint32_t address)
{
    return address - (uint32_t)boot_stack_guard < PAGE_SIZE;
}

static void explain_page_fault(const struct interrupt_frame *frame)
{
    uint32_t address = page_fault_address();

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
    if (is_past_stack(address))
        print(" Ran out of stack space.");
    print("\n");
}

void report_exception(uint32_t vector, uint32_t eip, uint32_t error_code)
{
    const char *name = names[vector];

    set_color(VGA_LIGHT_RED, VGA_BLACK);
    print("\nCPU exception ");
    print_dec(vector);
    print(": ");
    print(name ? name : "Reserved");
    print("\nEIP ");
    print_hex(eip);
    print(", error code ");
    print_hex(error_code);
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

    report_exception(frame->vector, frame->eip, frame->error_code);
    if (frame->vector == PAGE_FAULT)
        explain_page_fault(frame);
    stop_kernel();
}
