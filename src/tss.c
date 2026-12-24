#include "tss.h"

#include "gdt.h"
#include "idt.h"
#include "interrupts.h"
#include "panic.h"
#include "tasks.h"
#include "vga.h"

/*
 * A task state segment is how the CPU finds a stack it can trust. There are two
 * moments when it needs one:
 *
 * An interrupt in user mode can't use the program's stack, because there's no
 * telling where that is. The CPU takes esp0 from the current TSS instead.
 *
 * When something goes wrong, the CPU saves its state on the stack. If the stack
 * itself is the problem, that fails too, which is a double fault. For that one
 * it stores all registers in the current TSS and loads new ones from another.
 */
struct tss {
    uint32_t link;
    uint32_t esp0, ss0, esp1, ss1, esp2, ss2;
    uint32_t cr3, eip, eflags;
    uint32_t eax, ecx, edx, ebx, esp, ebp, esi, edi;
    uint32_t es, cs, ss, ds, fs, gs;
    uint32_t ldt;
    uint16_t trap, io_map_base;
};

_Static_assert(sizeof(struct tss) == 104, "the CPU expects 104 bytes");

#define EFLAGS_RESERVED 0x2     /* always set, and interrupts stay off */

static struct tss kernel_tss       __attribute__((aligned(128)));
static struct tss double_fault_tss __attribute__((aligned(128)));

static uint8_t stack[4096] __attribute__((aligned(16)));

static _Noreturn void on_double_fault(void)
{
    struct crash crash = { .vector = DOUBLE_FAULT, .eip = kernel_tss.eip };

    report_crash(&crash, task_name());
    if (is_past_stack(page_fault_address()))
        print("Ran out of stack space. Probably a function that keeps calling "
              "itself.\n");
    stop_kernel();
}

void tss_set_kernel_stack(uint32_t top)
{
    kernel_tss.esp0 = top;
}

void tss_init(void)
{
    uint32_t page_directory;

    __asm__ volatile("mov %%cr3, %0" : "=r"(page_directory));

    /*
     * With the I/O map past the end, programs can't use any I/O ports. It has
     * to be set, because 0 would mean that the map is right at the start.
     */
    kernel_tss = (struct tss){
        .ss0         = KERNEL_DATA_SELECTOR,
        .io_map_base = sizeof(struct tss),
    };

    double_fault_tss = (struct tss){
        .cr3    = page_directory,
        .eip    = (uint32_t)on_double_fault,
        .eflags = EFLAGS_RESERVED,
        .esp    = (uint32_t)(stack + sizeof(stack)),
        .cs     = KERNEL_CODE_SELECTOR,
        .es     = KERNEL_DATA_SELECTOR,
        .ss     = KERNEL_DATA_SELECTOR,
        .ds     = KERNEL_DATA_SELECTOR,
        .fs     = KERNEL_DATA_SELECTOR,
        .gs     = KERNEL_DATA_SELECTOR,
        .io_map_base = sizeof(struct tss),
    };

    gdt_set_tss(KERNEL_TSS_SELECTOR, (uint32_t)&kernel_tss, sizeof(kernel_tss));
    gdt_set_tss(DOUBLE_FAULT_TSS_SELECTOR, (uint32_t)&double_fault_tss,
                sizeof(double_fault_tss));
    idt_set_task_gate(DOUBLE_FAULT, DOUBLE_FAULT_TSS_SELECTOR);

    /* From here on the CPU knows where to store the old registers. */
    __asm__ volatile("ltr %w0" : : "r"(KERNEL_TSS_SELECTOR));
}
