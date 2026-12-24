#ifndef VGA_H
#define VGA_H

#include <stdint.h>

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

#endif
