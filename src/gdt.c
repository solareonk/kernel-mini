#include "gdt.h"

#include <stdint.h>

/*
 * The Global Descriptor Table tells the CPU which memory segments exist. We
 * don't want segmentation, so both segments start at 0 and cover all 4 GB.
 * Multiboot doesn't promise a usable GDT, so the kernel has to bring its own.
 */
static uint64_t gdt[] = {
    0,                      /* the CPU requires an empty first entry */
    0x00CF9A000000FFFF,     /* kernel code: ring 0, readable, 32-bit */
    0x00CF92000000FFFF,     /* kernel data: ring 0, writable, 32-bit */
};

struct gdt_pointer {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

void gdt_init(void)
{
    struct gdt_pointer pointer = {
        .limit = sizeof(gdt) - 1,
        .base  = (uint32_t)gdt,
    };

    /*
     * The CPU keeps using the old segments until their registers are reloaded.
     * CS can't be written with mov, hence the far jump.
     */
    __asm__ volatile(
        "lgdt %0\n\t"
        "ljmp %1, $1f\n"
        "1:\n\t"
        "mov %2, %%ds\n\t"
        "mov %2, %%es\n\t"
        "mov %2, %%fs\n\t"
        "mov %2, %%gs\n\t"
        "mov %2, %%ss"
        :
        : "m"(pointer), "i"(KERNEL_CODE_SELECTOR), "r"(KERNEL_DATA_SELECTOR)
        : "memory");
}
