#ifndef GDT_H
#define GDT_H

/*
 * Offsets of our segments in the GDT, which is what segment registers hold. For
 * user mode, the lowest two bits have to be set.
 */
#define KERNEL_CODE_SELECTOR      0x08
#define KERNEL_DATA_SELECTOR      0x10
#define USER_CODE_SELECTOR        (0x18 | 3)
#define USER_DATA_SELECTOR        (0x20 | 3)
#define KERNEL_TSS_SELECTOR       0x28
#define DOUBLE_FAULT_TSS_SELECTOR 0x30

#ifndef __ASSEMBLER__

#include <stdint.h>

void gdt_init(void);

/* Fills in one of the two TSS entries. */
void gdt_set_tss(uint16_t selector, uint32_t address, uint32_t size);

#endif

#endif
