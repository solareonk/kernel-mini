#include "screen.h"

#include "lib.h"

/* The character is in the low byte, and its color in the high one. */
static uint16_t cells[SCREEN_HEIGHT * SCREEN_WIDTH];

static int is_visible(int row, int column)
{
    return row >= 0 && row < SCREEN_HEIGHT &&
           column >= 0 && column < SCREEN_WIDTH;
}

void screen_put(int row, int column, uint8_t color, char c)
{
    if (is_visible(row, column))
        cells[row * SCREEN_WIDTH + column] =
            (uint16_t)((uint8_t)c | color << 8);
}

void screen_text(int row, int column, int width, uint8_t color,
                 const char *text)
{
    for (int i = 0; i < width; i++)
        screen_put(row, column + i, color, *text ? *text++ : ' ');
}

void screen_bar(int row, const char *left, const char *right)
{
    int width = (int)strlen(right) + 1;

    screen_text(row, 0, SCREEN_WIDTH, COLOR_BAR, left);
    screen_text(row, SCREEN_WIDTH - width, width, COLOR_BAR, right);
}

void screen_clear(void)
{
    for (int row = 0; row < SCREEN_HEIGHT; row++)
        screen_text(row, 0, SCREEN_WIDTH, COLOR_NORMAL, "");
}

int screen_show(int cursor_row, int cursor_column)
{
    uint32_t cursor = SCREEN_HEIGHT * SCREEN_WIDTH;

    if (is_visible(cursor_row, cursor_column))
        cursor = (uint32_t)(cursor_row * SCREEN_WIDTH + cursor_column);
    return (int)system_call(SYSCALL_SHOW_SCREEN, (uint32_t)cells, cursor, 0);
}
