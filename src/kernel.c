#include <stdint.h>

#include "fat.h"
#include "gdt.h"
#include "heap.h"
#include "idt.h"
#include "keyboard.h"
#include "multiboot.h"
#include "pages.h"
#include "paging.h"
#include "panic.h"
#include "pic.h"
#include "process.h"
#include "shell.h"
#include "tasks.h"
#include "timer.h"
#include "tss.h"
#include "vga.h"

static void test_page_allocator(void)
{
    volatile uint32_t *page = page_alloc();

    if (!page)
        panic("There is no free memory.");
    *page = 0xCAFEF00D;
    if (*page != 0xCAFEF00D)
        panic("Memory doesn't keep what is written to it.");
    page_free((void *)page);

    print("Allocated page ");
    print_hex((uint32_t)page);
    print(", wrote to it, and freed it.\n");
}

static void test_heap(void)
{
    volatile char *bytes = kmalloc(100);

    if (!bytes)
        panic("There is no memory for the heap.");
    for (int i = 0; i < 100; i++)
        bytes[i] = (char)i;
    for (int i = 0; i < 100; i++)
        if (bytes[i] != (char)i)
            panic("The heap doesn't keep what is written to it.");
    kfree((void *)bytes);

    print("Allocated 100 bytes at ");
    print_hex((uint32_t)bytes);
    print(", wrote to them, and freed them.\n");
}

static void find_disk(void)
{
    switch (fat_init()) {
    case FAT_OK:
        print("Found a FAT16 disk.\n\n");
        break;
    case FAT_NO_DISK:
        print("No disk found.\n\n");
        break;
    default:
        print("The disk isn't FAT16, so its files can't be read.\n\n");
        break;
    }
}

/* Called from boot.S, which halts the CPU once this returns. */
void kernel_main(uint32_t magic, const struct multiboot_info *multiboot_info)
{
    set_color(VGA_LIGHT_GREY, VGA_BLACK);
    clear_screen();
    clear_status(0, VGA_WIDTH);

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

    pages_init(multiboot_info);
    print("Found ");
    print_dec(pages_free_count());
    print(" free pages of RAM (");
    print_dec(pages_free_count() / (1024 * 1024 / PAGE_SIZE));
    print(" MB).\n");
    test_page_allocator();
    paging_init();
    tss_init();
    print("Turned on paging.\n");
    test_heap();
    tasks_init();
    process_init();
    print("Set up multitasking.\n");
    find_disk();

    pic_init();
    timer_init();
    keyboard_init();
    __asm__ volatile("sti");

    set_color(VGA_WHITE, VGA_BLACK);
    print("Keyboard ready. Type help for a list of commands.\n");
    if (!task_create("shell", shell_run))
        panic("There is not enough memory to start the shell.");

    /* We're the idle task now. Sleep until an interrupt brings some work. */
    for (;;)
        __asm__ volatile("hlt");
}
