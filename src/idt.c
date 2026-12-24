#include "idt.h"

#include "gdt.h"
#include "interrupts.h"
#include "pic.h"
#include "syscall_numbers.h"

#define IDT_ENTRIES 256
#define STUB_COUNT  (EXCEPTION_COUNT + IRQ_COUNT)

/* Present, ring 0, 32-bit interrupt gate. */
#define GATE_FLAGS 0x8E

/* The same, but programs may trigger it themselves. */
#define USER_GATE_FLAGS 0xEE

/* Present, ring 0, task gate. */
#define TASK_GATE_FLAGS 0x85

/* One entry per interrupt number. The handler address is split in two. */
struct idt_entry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t  zero;
    uint8_t  flags;
    uint16_t offset_high;
} __attribute__((packed));

struct idt_pointer {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

/* Entry points from interrupt_entry.S, by interrupt number. */
extern const uint32_t interrupt_stubs[STUB_COUNT];
extern const uint32_t syscall_stub;

/* Entries left at zero have no handler, so using one raises exception 13. */
static struct idt_entry idt[IDT_ENTRIES];

static void set_gate(int vector, uint32_t handler, uint8_t flags)
{
    idt[vector] = (struct idt_entry){
        .offset_low  = handler & 0xFFFF,
        .selector    = KERNEL_CODE_SELECTOR,
        .flags       = flags,
        .offset_high = handler >> 16,
    };
}

void idt_set_task_gate(int vector, uint16_t selector)
{
    idt[vector] = (struct idt_entry){
        .selector = selector,
        .flags    = TASK_GATE_FLAGS,
    };
}

void idt_init(void)
{
    for (int vector = 0; vector < STUB_COUNT; vector++)
        set_gate(vector, interrupt_stubs[vector], GATE_FLAGS);
    set_gate(SYSCALL_VECTOR, syscall_stub, USER_GATE_FLAGS);

    struct idt_pointer pointer = {
        .limit = sizeof(idt) - 1,
        .base  = (uint32_t)idt,
    };
    __asm__ volatile("lidt %0" : : "m"(pointer), "m"(idt));
}
