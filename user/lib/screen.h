#ifndef SCREEN_H
#define SCREEN_H

#include <stdint.h>

/*
 * For programs that use the whole screen. Draw everything first, and then show
 * it at once. The normal screen comes back when the program ends, prints
 * something, or runs another program.
 *
 * The bottom line isn't included. That one is for programs in the background.
 */
#define SCREEN_WIDTH  80
#define SCREEN_HEIGHT 24

/* The first digit is the color behind the text, and the second is the text. */
#define COLOR_NORMAL 0x07
#define COLOR_BRIGHT 0x0F
#define COLOR_BAR    0x70
#define COLOR_MARKED 0x1F   /* something that is selected */
#define COLOR_ERROR  0x4F

void screen_clear(void);

/* These ignore whatever is outside of the screen. */
void screen_put(int row, int column, uint8_t color, char c);

/* Draws text that takes up exactly this much space, cut off or with spaces. */
void screen_text(int row, int column, int width, uint8_t color,
                 const char *text);

/* Draws a bar over the whole row, with text at both ends. */
void screen_bar(int row, const char *left, const char *right);

/*
 * Shows what was drawn, with the cursor in this place. A cursor outside of the
 * screen is invisible. Returns -1 if the program runs in the background, where
 * it doesn't have a screen.
 */
int screen_show(int cursor_row, int cursor_column);

#endif
