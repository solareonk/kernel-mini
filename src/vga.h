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
 * The bottom line stays put when the rest scrolls or gets cleared. Everything
 * above shares one cursor and one color, and is for the shell and the program
 * in front. Whatever runs in the background should stick to this.
 */
void show_status(size_t column, size_t width, const char *text);
void clear_status(size_t column, size_t width);

#endif
