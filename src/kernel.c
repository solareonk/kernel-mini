#include <stdint.h>

#include "gdt.h"
#include "idt.h"
#include "vga.h"

#define MULTIBOOT_BOOTLOADER_MAGIC 0x2BADB002u

/* Called from boot.S, which halts the CPU once this returns. */
void kernel_main(uint32_t magic, uint32_t multiboot_info)
{
    (void)multiboot_info;

    set_color(VGA_LIGHT_GREY, VGA_BLACK);
    clear_screen();

    if (magic != MULTIBOOT_BOOTLOADER_MAGIC) {
        set_color(VGA_LIGHT_RED, VGA_BLACK);
        print("This kernel needs to be started by a Multiboot bootloader.\n");
        return;
    }

    set_color(VGA_LIGHT_GREEN, VGA_BLACK);
    print("Hello from kernel-mini!\n\n");

    set_color(VGA_LIGHT_GREY, VGA_BLACK);
    print("Booted into 32-bit protected mode.\n");
    print("This text was written straight to VGA memory at 0xB8000.\n");

    gdt_init();
    idt_init();
    print("Loaded the GDT and IDT.\n\n");

    print("Triggering a breakpoint to test the IDT.\n");
    __asm__ volatile("int3");
    print("Back in kernel_main.\n\n");

    set_color(VGA_WHITE, VGA_BLACK);
    print("All done. Halting the CPU.\n");
}
