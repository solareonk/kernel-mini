#include "dialog.h"

#include "lib.h"
#include "path.h"
#include "screen.h"
#include "text.h"

static const char *all_keys = "";
static char        message[SCREEN_WIDTH];
static uint8_t     message_color;
static int         interrupts;

void dialog_set_keys(const char *keys)
{
    all_keys = keys;
}

void dialog_say(uint8_t color, const char *before, const char *name,
                const char *after)
{
    size_t room = sizeof(message) - 2 - strlen(before) - strlen(after);

    message[0] = '\0';
    append(message, sizeof(message), " ");
    append(message, sizeof(message), before);
    append_end(message, sizeof(message), name, room);
    append(message, sizeof(message), after);
    message_color = color;
}

void dialog_show(int cursor_row, int cursor_column)
{
    if (screen_show(cursor_row, cursor_column) < 0) {
        /* Stay for a moment, or nobody can read this on the bottom line. */
        print("Use run, not start.\n");
        sleep(3000);
        exit(1);
    }
}

static int show_and_wait(int cursor_row, int cursor_column)
{
    dialog_show(cursor_row, cursor_column);

    int key = read_key();

    interrupts = key == KEY_CONTROL('c') ? interrupts + 1 : 0;
    return key;
}

int dialog_read_key(int cursor_row, int cursor_column)
{
    if (*message)
        screen_text(DIALOG_ROW, 0, SCREEN_WIDTH, message_color, message);
    else
        screen_text(DIALOG_ROW, 0, SCREEN_WIDTH, COLOR_BAR, all_keys);
    message[0] = '\0';
    return show_and_wait(cursor_row, cursor_column);
}

int dialog_ask(const char *before, const char *name, const char *after)
{
    dialog_say(COLOR_BAR, before, name, after);
    return dialog_read_key(DIALOG_ROW, (int)strlen(message));
}

/* Draws the end of the text if it's too long, because that's where you type. */
static int draw_text(const char *question, const char *text, uint8_t color)
{
    size_t start  = strlen(question) + 1;
    size_t room   = SCREEN_WIDTH - 1 - start;
    size_t length = strlen(text);

    if (length > room) {
        text  += length - room;
        length = room;
    }
    screen_text(DIALOG_ROW, 0, SCREEN_WIDTH, COLOR_BAR, "");
    screen_text(DIALOG_ROW, 1, (int)start - 1, COLOR_BAR, question);
    screen_text(DIALOG_ROW, (int)start, (int)length, color, text);
    return (int)(start + length);
}

bool dialog_read_text(const char *question, char *text, size_t size)
{
    char   typed[NAME_SIZE] = "";
    size_t length;
    bool   selected = *text != '\0';    /* the next key replaces all of it */

    append(typed, sizeof(typed), text);
    length = strlen(typed);

    for (;;) {
        int column = draw_text(question, typed,
                               selected ? COLOR_MARKED : COLOR_BAR);
        int key    = show_and_wait(DIALOG_ROW, column);

        if (key == KEY_ESCAPE || key == KEY_CONTROL('c'))
            return false;
        if (key == '\n')
            break;
        if (key == '\b' || (key >= ' ' && key <= '~')) {
            if (selected)
                length = 0;
            else if (key == '\b' && length > 0)
                length--;
            if (key != '\b' && length + 1 < size)
                typed[length++] = (char)key;
            typed[length] = '\0';
        }
        selected = false;
    }

    if (length == 0)
        return false;
    memcpy(text, typed, length + 1);
    return true;
}

int dialog_interrupts(void)
{
    return interrupts;
}
