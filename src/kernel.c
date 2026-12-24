#include <stddef.h>
#include <stdint.h>

#define MULTIBOOT_BOOTLOADER_MAGIC 0x2BADB002u

#define VGA_WIDTH  80
#define VGA_HEIGHT 25

enum vga_color {
    VGA_BLACK       = 0,
    VGA_LIGHT_GREY  = 7,
    VGA_LIGHT_GREEN = 10,
    VGA_LIGHT_RED   = 12,
    VGA_WHITE       = 15,
};

/*
 * VGA text-mode screen memory. Each cell is 16 bits: the low byte is the
 * character, the high byte is its color. volatile keeps the compiler from
 * dropping writes that look like nobody reads them.
 */
static volatile uint16_t *const vga = (volatile uint16_t *)0xB8000;

static size_t  cursor_row;
static size_t  cursor_col;
static uint8_t text_color;

static uint16_t vga_cell(char c)
{
    return (uint16_t)((uint8_t)c | (text_color << 8));
}

static void set_color(enum vga_color fg, enum vga_color bg)
{
    text_color = (uint8_t)(fg | (bg << 4));
}

static void clear_row(size_t row)
{
    for (size_t col = 0; col < VGA_WIDTH; col++)
        vga[row * VGA_WIDTH + col] = vga_cell(' ');
}

static void clear_screen(void)
{
    for (size_t row = 0; row < VGA_HEIGHT; row++)
        clear_row(row);
    cursor_row = 0;
    cursor_col = 0;
}

static void scroll_up(void)
{
    for (size_t i = 0; i < (VGA_HEIGHT - 1) * VGA_WIDTH; i++)
        vga[i] = vga[i + VGA_WIDTH];
    clear_row(VGA_HEIGHT - 1);
}

static void new_line(void)
{
    cursor_col = 0;
    if (cursor_row == VGA_HEIGHT - 1)
        scroll_up();
    else
        cursor_row++;
}

static void put_char(char c)
{
    if (c == '\n') {
        new_line();
        return;
    }

    vga[cursor_row * VGA_WIDTH + cursor_col] = vga_cell(c);
    if (++cursor_col == VGA_WIDTH)
        new_line();
}

static void print(const char *s)
{
    while (*s)
        put_char(*s++);
}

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
    print("This text was written straight to VGA memory at 0xB8000.\n\n");

    set_color(VGA_WHITE, VGA_BLACK);
    print("All done. Halting the CPU.\n");
}
