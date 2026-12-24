#ifndef VGA_H
#define VGA_H

#include <stddef.h>
#include <stdint.h>

#define VGA_WIDTH 80

enum vga_color {
    VGA_BLACK       = 0,
    VGA_LIGHT_GREY  = 7,
    VGA_LIGHT_GREEN = 10,
    VGA_LIGHT_RED   = 12,
    VGA_WHITE       = 15,
};

void set_color(enum vga_color fg, enum vga_color bg);
void clear_screen(void);
void put_char(char c);
void print(const char *s);
void print_dec(uint32_t value);
void print_hex(uint32_t value);

/* For text that could contain anything. Shows what it can. */
void print_text(const char *text, size_t size);

/* Moves to the start of a line, unless the cursor is there already. */
void finish_line(void);

/* Adds spaces so that whatever comes next lines up. */
void print_padded(const char *s, size_t width);

/*
 * A program can draw on everything but the bottom line. What was there before
 * is kept, and comes back with show_text or as soon as anything is printed.
 * Each cell has its character in the low byte and its color in the high one. A
 * cursor of PICTURE_CELLS or more is invisible.
 */
#define PICTURE_CELLS (VGA_WIDTH * 24)

void show_picture(const uint16_t *cells, uint32_t cursor);
void show_text(void);

/*
 * The bottom line stays put when the rest scrolls or gets cleared. Everything
 * above shares one cursor and one color, and is for the shell and the program
 * in front. Whatever runs in the background should stick to this.
 */
void show_status(size_t column, size_t width, const char *text);
void clear_status(size_t column, size_t width);

#endif
