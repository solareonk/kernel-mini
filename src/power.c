#include "power.h"

#include <stdint.h>

#include "fat.h"
#include "io.h"
#include "vga.h"

/* On a PC, the keyboard controller can also pull the CPU's reset line. */
#define CONTROLLER_PORT 0x64
#define CONTROLLER_BUSY 0x02
#define RESET_CPU 0xFE

/*
 * Real computers each have their own way to turn off, described in their ACPI
 * tables. The kernel can't read those yet, but QEMU always uses this port.
 */
#define QEMU_POWER_PORT 0x604
#define QEMU_POWER_OFF  0x2000

/* Roughly 100 ms. A write to port 0x80 does nothing but take a microsecond. */
#define PATIENCE 100000

void power_reboot(void)
{
    fat_finish();
    __asm__ volatile("cli");

    for (int i = 0; i < PATIENCE && (inb(CONTROLLER_PORT) & CONTROLLER_BUSY); i++)
        outb(0x80, 0);
    outb(CONTROLLER_PORT, RESET_CPU);
    for (int i = 0; i < PATIENCE; i++)
        outb(0x80, 0);

    /*
     * Still here, so force it. Without an IDT the CPU can't handle the
     * breakpoint, or the errors that follow from it, and resets itself.
     */
    static const struct {
        uint16_t limit;
        uint32_t base;
    } __attribute__((packed)) no_idt;

    __asm__ volatile("lidt %0; int3" : : "m"(no_idt));
    for (;;)
        __asm__ volatile("hlt");
}

void power_off(void)
{
    fat_finish();
    __asm__ volatile("cli");
    outw(QEMU_POWER_PORT, QEMU_POWER_OFF);

    print("It's now safe to turn off your computer.\n");
    for (;;)
        __asm__ volatile("hlt");
}
