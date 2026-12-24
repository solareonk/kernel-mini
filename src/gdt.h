#ifndef GDT_H
#define GDT_H

#include <stdint.h>

/* Offsets of our segments in the GDT, which is what segment registers hold. */
#define KERNEL_CODE_SELECTOR      0x08
#define KERNEL_DATA_SELECTOR      0x10
#define KERNEL_TSS_SELECTOR       0x18
#define DOUBLE_FAULT_TSS_SELECTOR 0x20

void gdt_init(void);

/* Fills in one of the two TSS entries. */
void gdt_set_tss(uint16_t selector, uint32_t address, uint32_t size);

#endif
