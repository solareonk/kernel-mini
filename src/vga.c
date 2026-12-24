#include "vga.h"

#include <stdbool.h>

#include "interrupts.h"
#include "io.h"

/* The screen has 25 rows. The last one is for show_status. */
#define VGA_HEIGHT 24
#define STATUS_ROW VGA_HEIGHT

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

/* The text, while a program shows a picture instead. */
static uint16_t hidden_text[PICTURE_CELLS];
static bool     is_text_hidden;

static uint16_t vga_cell(char c)
{
    return (uint16_t)((uint8_t)c | (text_color << 8));
}

void set_color(enum vga_color fg, enum vga_color bg)
{
    text_color = (uint8_t)(fg | (bg << 4));
}

static void place_cursor(size_t position)
{
    outb(CRTC_INDEX, CRTC_CURSOR_HIGH);
    outb(CRTC_DATA, (uint8_t)(position >> 8));
    outb(CRTC_INDEX, CRTC_CURSOR_LOW);
    outb(CRTC_DATA, (uint8_t)position);
}

static void move_cursor(void)
{
    place_cursor(cursor_row * VGA_WIDTH + cursor_col);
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
    if (cursor_row >= VGA_HEIGHT - 1)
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
    /* Another task that prints in the middle of this would mix up the cursor. */
    uint32_t flags = disable_interrupts();

    show_text();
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
    restore_interrupts(flags);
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

void print_text(const char *text, size_t size)
{
    for (size_t i = 0; i < size; i++) {
        char c = text[i];

        if (c == '\n' || (c >= ' ' && c < 127)) {
            put_char(c);
        } else if (c == '\t') {
            do
                put_char(' ');
            while (cursor_col % 8 != 0);
        } else if (c != '\r') {
            put_char('?');
        }
    }
}

void finish_line(void)
{
    if (cursor_col > 0)
        put_char('\n');
}

void print_padded(const char *s, size_t width)
{
    size_t length = 0;

    for (; s[length]; length++)
        put_char(s[length]);
    for (; length < width; length++)
        put_char(' ');
}

void show_picture(const uint16_t *cells, uint32_t cursor)
{
    uint32_t flags = disable_interrupts();

    for (size_t i = 0; i < PICTURE_CELLS; i++) {
        if (!is_text_hidden)
            hidden_text[i] = vga[i];
        vga[i] = cells[i];
    }
    is_text_hidden = true;

    /* There is nothing to see behind the last row. */
    place_cursor(cursor < PICTURE_CELLS ? cursor
                                        : (STATUS_ROW + 1) * VGA_WIDTH);
    restore_interrupts(flags);
}

void show_text(void)
{
    uint32_t flags = disable_interrupts();

    if (is_text_hidden) {
        for (size_t i = 0; i < PICTURE_CELLS; i++)
            vga[i] = hidden_text[i];
        is_text_hidden = false;
        move_cursor();
    }
    restore_interrupts(flags);
}

static void fill_status(size_t column, size_t width, const char *text,
                        uint16_t color)
{
    for (size_t col = column; col < column + width && col < VGA_WIDTH; col++) {
        char c = *text ? *text++ : ' ';

        vga[STATUS_ROW * VGA_WIDTH + col] = (uint16_t)((uint8_t)c | color << 8);
    }
}

void show_status(size_t column, size_t width, const char *text)
{
    fill_status(column, width, text, VGA_BLACK | VGA_LIGHT_GREY << 4);
}

void clear_status(size_t column, size_t width)
{
    fill_status(column, width, "", VGA_LIGHT_GREY | VGA_BLACK << 4);
}
