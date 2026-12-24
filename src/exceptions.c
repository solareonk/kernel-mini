#include "interrupts.h"
#include "pages.h"
#include "panic.h"
#include "process.h"
#include "tasks.h"
#include "vga.h"
#include "window.h"

/* Bits in the error code of a page fault. */
#define FAULT_PAGE_PRESENT 0x1
#define FAULT_WRITE        0x2
#define FAULT_USER         0x4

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

uint32_t page_fault_address(void)
{
    uint32_t address;

    /* The CPU leaves it in CR2. */
    __asm__ volatile("mov %%cr2, %0" : "=r"(address));
    return address;
}

static void explain_page_fault(const struct crash *crash)
{
    uint32_t address = crash->address;

    if (crash->error_code & FAULT_WRITE)
        print("Tried to write to ");
    else if (address == crash->eip)
        print("Tried to run code at ");
    else
        print("Tried to read ");
    print_hex(address);

    bool user      = crash->error_code & FAULT_USER;
    bool in_window = address >= WINDOW_START && address < WINDOW_END;

    if (!(crash->error_code & FAULT_PAGE_PRESENT))
        print(", which isn't mapped.");
    else if (user && !in_window)
        print(", which belongs to the kernel.");
    else
        print(", which is read-only.");

    /* Page 0 is never mapped. A struct field at NULL is a bit above 0. */
    if (address < PAGE_SIZE)
        print(" Probably a null pointer.");
    if (user ? address >= USER_STACK_GAP && address < USER_STACK_BOTTOM
             : is_past_stack(address))
        print(" Ran out of stack space.");
    print("\n");
}

void report_crash(const struct crash *crash, const char *task)
{
    const char *name = names[crash->vector];

    set_color(VGA_LIGHT_RED, VGA_BLACK);
    print("\nCPU exception ");
    print_dec(crash->vector);
    print(": ");
    print(name ? name : "Reserved");
    if (task) {
        print(" in task ");
        print(task);
    }
    print("\nEIP ");
    print_hex(crash->eip);
    print(", error code ");
    print_hex(crash->error_code);
    print("\n");
    if (crash->vector == PAGE_FAULT)
        explain_page_fault(crash);
}

void handle_exception(const struct interrupt_frame *frame)
{
    if (frame->vector == BREAKPOINT) {
        print("Caught a breakpoint. Returning to ");
        print_hex(frame->eip);
        print(".\n");
        return;
    }

    struct crash crash = {
        .vector     = frame->vector,
        .eip        = frame->eip,
        .error_code = frame->error_code,
        .address    = page_fault_address(),
    };

    if (is_from_user(frame))
        process_end((struct process_ending){
            .result = PROCESS_CRASHED,
            .crash  = crash,
        });
    report_crash(&crash, task_name());
    stop_kernel();
}
