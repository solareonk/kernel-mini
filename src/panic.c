#include "panic.h"

#include "vga.h"

void panic(const char *reason)
{
    __asm__ volatile("cli");
    set_color(VGA_LIGHT_RED, VGA_BLACK);
    print("\n");
    print(reason);
    print("\n");
    stop_kernel();
}

void stop_kernel(void)
{
    print("The kernel can't continue. Halting the CPU.\n");
    for (;;)
        __asm__ volatile("cli; hlt");
}
