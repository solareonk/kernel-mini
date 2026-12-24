#ifndef MULTIBOOT_H
#define MULTIBOOT_H

#include <stdint.h>

#define MULTIBOOT_BOOTLOADER_MAGIC 0x2BADB002u

/* Set in multiboot_info.flags when the memory map fields are filled in. */
#define MULTIBOOT_HAS_MEMORY_MAP (1u << 6)

#define MULTIBOOT_MEMORY_AVAILABLE 1

/* What the bootloader tells us about the machine. We only need the start. */
struct multiboot_info {
    uint32_t flags;
    uint32_t mem_lower;
    uint32_t mem_upper;
    uint32_t boot_device;
    uint32_t cmdline;
    uint32_t mods_count;
    uint32_t mods_addr;
    uint32_t syms[4];
    uint32_t mmap_length;
    uint32_t mmap_addr;
};

struct multiboot_mmap_entry {
    uint32_t size;      /* of the rest of the entry, so without this field */
    uint64_t base;
    uint64_t length;
    uint32_t type;
} __attribute__((packed));

#endif
