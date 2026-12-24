#include "vga.h"

#include <stddef.h>

#include "io.h"

#define VGA_WIDTH  80
#define VGA_HEIGHT 25

/* The blinking cursor is moved through these two ports. */
#define CRTC_INDEX       0x3D4
#define CRTC_DATA        0x3D5
#define CRTC_CURSOR_HIGH 0x0E
#define CRTC_CURSOR_LOW  0x0F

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

void set_color(enum vga_color fg, enum vga_color bg)
{
    text_color = (uint8_t)(fg | (bg << 4));
}

static void move_cursor(void)
{
    uint16_t position = (uint16_t)(cursor_row * VGA_WIDTH + cursor_col);

    outb(CRTC_INDEX, CRTC_CURSOR_HIGH);
    outb(CRTC_DATA, (uint8_t)(position >> 8));
    outb(CRTC_INDEX, CRTC_CURSOR_LOW);
    outb(CRTC_DATA, (uint8_t)position);
}

static void clear_row(size_t row)
{
    for (size_t col = 0; col < VGA_WIDTH; col++)
        vga[row * VGA_WIDTH + col] = vga_cell(' ');
}

void clear_screen(void)
{
    for (size_t row = 0; row < VGA_HEIGHT; row++)
        clear_row(row);
    cursor_row = 0;
    cursor_col = 0;
    move_cursor();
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

static void back_space(void)
{
    if (cursor_col > 0) {
        cursor_col--;
    } else if (cursor_row > 0) {
        cursor_row--;
        cursor_col = VGA_WIDTH - 1;
    }
    vga[cursor_row * VGA_WIDTH + cursor_col] = vga_cell(' ');
}

void put_char(char c)
{
    if (c == '\n') {
        new_line();
    } else if (c == '\b') {
        back_space();
    } else {
        vga[cursor_row * VGA_WIDTH + cursor_col] = vga_cell(c);
        if (++cursor_col == VGA_WIDTH)
            new_line();
    }
    move_cursor();
}

void print(const char *s)
{
    while (*s)
        put_char(*s++);
}

void print_dec(uint32_t value)
{
    if (value >= 10)
        print_dec(value / 10);
    put_char((char)('0' + value % 10));
}

void print_hex(uint32_t value)
{
    print("0x");
    for (int shift = 28; shift >= 0; shift -= 4)
        put_char("0123456789ABCDEF"[(value >> shift) & 0xF]);
}
