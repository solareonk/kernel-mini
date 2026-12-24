#include "dialog.h"
#include "lib.h"
#include "path.h"
#include "screen.h"
#include "text.h"

/*
 * A text editor. The text is one long string, and every place in it is just a
 * number: how many characters come before it. That's simple, and computers are
 * so fast that nobody notices how often we look for the start of a line.
 */
#define TEXT_SIZE (256 * 1024)

/* Between the title and the bottom row. */
#define TEXT_ROW  1
#define TEXT_ROWS 22

#define TITLE_WIDTH 40

/* Tabs in the file go to the next multiple of 8. We type spaces ourselves. */
#define TAB_WIDTH    8
#define INDENT_WIDTH 4

/* What next_line returns after the last one. No line can start there. */
#define NO_LINE (TEXT_SIZE + 1)

static char   text[TEXT_SIZE];
static size_t size;
static bool   changed;          /* since it was last saved */
static size_t cursor;
static size_t wanted_column;    /* where Up and Down try to keep the cursor */
static size_t top;              /* the start of the first line on the screen */
static size_t marked;           /* characters after the cursor that we found */

/* Lines that were cut. The last one may need a '\n' that wasn't in the text. */
static char   cut[TEXT_SIZE + 1];
static size_t cut_size;
static bool   cutting;          /* the next line goes with the ones before it */

/* No longer than what still fits on the bottom row. */
static char searched[71];

static char path[NAME_SIZE];

static size_t line_start(size_t position)
{
    while (position > 0 && text[position - 1] != '\n')
        position--;
    return position;
}

static size_t line_end(size_t position)
{
    while (position < size && text[position] != '\n')
        position++;
    return position;
}

static size_t next_line(size_t position)
{
    position = line_end(position);
    return position < size ? position + 1 : NO_LINE;
}

/* Goes back this many lines, or to the start of the text. */
static size_t lines_up(size_t position, int count)
{
    position = line_start(position);
    while (count-- > 0 && position > 0)
        position = line_start(position - 1);
    return position;
}

static size_t lines_down(size_t position, int count)
{
    while (count-- > 0 && position != NO_LINE)
        position = next_line(position);
    return position;
}

/* Returns the column after a character. */
static size_t column_after(size_t column, char c)
{
    return c == '\t' ? (column / TAB_WIDTH + 1) * TAB_WIDTH : column + 1;
}

static size_t column_of(size_t position)
{
    size_t column = 0;

    for (size_t i = line_start(position); i < position; i++)
        column = column_after(column, text[i]);
    return column;
}

/* Finds the place in a line that is closest to the column Up and Down want. */
static size_t place_in_line(size_t start)
{
    size_t position = start;
    size_t column   = 0;

    while (position < size && text[position] != '\n') {
        column = column_after(column, text[position]);
        if (column > wanted_column)
            break;
        position++;
    }
    return position;
}

static void go_to(size_t position)
{
    cursor        = position;
    wanted_column = column_of(position);
}

static void move_up(void)
{
    size_t start = line_start(cursor);

    if (start > 0)
        cursor = place_in_line(line_start(start - 1));
}

static void move_down(void)
{
    size_t next = next_line(cursor);

    if (next != NO_LINE)
        cursor = place_in_line(next);
}

/* The view moves along, so the cursor stays where it is on the screen. */
static void page_up(void)
{
    /* One line stays in view, to see where you were. */
    for (int i = 1; i < TEXT_ROWS && line_start(cursor) > 0; i++) {
        move_up();
        top = lines_up(top, 1);
    }
}

static void page_down(void)
{
    for (int i = 1; i < TEXT_ROWS && next_line(cursor) != NO_LINE; i++) {
        move_down();
        if (lines_down(top, TEXT_ROWS) != NO_LINE)
            top = next_line(top);
    }
}

/* Returns false if there is no room for it. */
static bool insert(size_t position, const char *from, size_t count)
{
    if (count > TEXT_SIZE - size) {
        dialog_say(COLOR_ERROR, "The file is full. 256 KB is the limit.", "", "");
        return false;
    }
    memmove(text + position + count, text + position, size - position);
    memcpy(text + position, from, count);
    size   += count;
    changed = true;
    return true;
}

static void erase(size_t position, size_t count)
{
    size -= count;
    memmove(text + position, text + position + count, size - position);
    changed = true;

    /* The first line on the screen may be part of the one above it now. */
    if (top > position)
        top = line_start(position);
}

static void type(char c)
{
    if (insert(cursor, &c, 1))
        go_to(cursor + 1);
}

static void indent(void)
{
    size_t count = INDENT_WIDTH - column_of(cursor) % INDENT_WIDTH;

    if (insert(cursor, "    ", count))
        go_to(cursor + count);
}

static void cut_line(bool add)
{
    size_t start = line_start(cursor);
    size_t next  = next_line(cursor);
    size_t count = (next != NO_LINE ? next : size) - start;

    if (count == 0) {
        dialog_say(COLOR_BAR, "There is nothing to cut here.", "", "");
        return;
    }

    /* This always fits, because all of it was in the text at the same time. */
    if (!add)
        cut_size = 0;
    memcpy(cut + cut_size, text + start, count);
    cut_size += count;
    if (cut[cut_size - 1] != '\n')
        cut[cut_size++] = '\n';

    erase(start, count);
    go_to(start);
    cutting = true;
}

/* Whole lines go above this one, so that they never break it in two. */
static void paste(void)
{
    if (cut_size == 0)
        dialog_say(COLOR_BAR, "There is nothing to paste yet.", "", "");
    else if (insert(line_start(cursor), cut, cut_size))
        go_to(cursor + cut_size);
}

static bool is_match(size_t position, size_t length)
{
    if (length > size - position)
        return false;
    for (size_t i = 0; i < length; i++)
        if (to_lower(text[position + i]) != to_lower(searched[i]))
            return false;
    return true;
}

/* Goes to the first match that starts in this part of the text. */
static bool search(size_t from, size_t to)
{
    size_t length = strlen(searched);

    for (size_t position = from; position < to; position++) {
        if (is_match(position, length)) {
            go_to(position);
            marked = length;
            return true;
        }
    }
    return false;
}

static void find(void)
{
    if (!dialog_read_text("Find: ", searched, sizeof(searched)))
        return;
    if (search(cursor + 1, size))
        return;
    if (search(0, size))
        dialog_say(COLOR_BAR, "Went on from the top.", "", "");
    else
        dialog_say(COLOR_BAR, "There is no ", searched, " in this file.");
}

static bool save(void)
{
    int result = write_file(path, text, size);

    if (result == NOT_FOUND) {
        dialog_say(COLOR_ERROR, "The folder for ", path, " doesn't exist.");
        return false;
    }
    if (result < 0) {
        dialog_say(COLOR_ERROR, "", path,
                   " can't be saved. The disk may be full.");
        return false;
    }

    char saved[40] = "Saved ";

    append_number(saved, sizeof(saved), size);
    append(saved, sizeof(saved), size == 1 ? " byte to " : " bytes to ");
    dialog_say(COLOR_BAR, saved, path, ".");
    changed = false;
    return true;
}

/* Returns false if the person changed their mind, or saving didn't work. */
static bool may_quit(void)
{
    if (!changed)
        return true;

    switch (dialog_ask("Save first? Y or N, any other key to go back.", "", "")) {
    case 'y':
    case 'Y':
        return save();
    case 'n':
    case 'N':
        return true;
    default:
        return false;
    }
}

static void explain_interrupt(void)
{
    if (!changed)
        dialog_say(COLOR_BAR, "Ctrl+Q leaves the editor.", "", "");
    else
        dialog_say(COLOR_BAR, "Ctrl+Q leaves the editor. Press Ctrl+C ",
                   dialog_interrupts() == 1 ? "twice" : "once",
                   " more to drop your changes.");
}

/* Returns false if it's time to go. */
static bool handle_key(int key)
{
    bool was_cutting = cutting;

    cutting = false;
    marked  = 0;

    switch (key) {
    case KEY_UP:
        move_up();
        break;
    case KEY_DOWN:
        move_down();
        break;
    case KEY_PAGE_UP:
        page_up();
        break;
    case KEY_PAGE_DOWN:
        page_down();
        break;
    case KEY_LEFT:
        go_to(cursor > 0 ? cursor - 1 : 0);
        break;
    case KEY_RIGHT:
        go_to(cursor < size ? cursor + 1 : size);
        break;
    case KEY_HOME:
        go_to(line_start(cursor));
        break;
    case KEY_END:
        go_to(line_end(cursor));
        break;
    case '\b':
        if (cursor > 0) {
            go_to(cursor - 1);
            erase(cursor, 1);
        }
        break;
    case KEY_DELETE:
        if (cursor < size) {
            erase(cursor, 1);
            go_to(cursor);
        }
        break;
    case '\t':
        indent();
        break;
    case KEY_CONTROL('k'):
        cut_line(was_cutting);
        break;
    case KEY_CONTROL('u'):
        paste();
        break;
    case KEY_CONTROL('f'):
        find();
        break;
    case KEY_CONTROL('s'):
        save();
        break;
    case KEY_CONTROL('c'):
        explain_interrupt();
        break;
    case KEY_CONTROL('q'):
        return !may_quit();
    default:
        if (key == '\n' || (key >= ' ' && key <= '~'))
            type((char)key);
        break;
    }
    return true;
}

/* Scrolls until the line with the cursor is on the screen. */
static void follow_cursor(void)
{
    size_t line  = line_start(cursor);
    size_t below = lines_down(top, TEXT_ROWS);

    if (line >= top && line < below)
        return;
    if (line == below)
        top = next_line(top);
    else if (line == lines_up(top, 1))
        top = line;
    else
        top = lines_up(line, TEXT_ROWS / 2);
}

/*
 * Returns the first column to show if this one has to be visible. That goes in
 * steps of half a screen, and the edges stay free for the arrows.
 */
static size_t first_column(size_t column)
{
    size_t step = SCREEN_WIDTH / 2;
    size_t last = SCREEN_WIDTH - 1;

    return column < last ? 0 : ((column - last) / step + 1) * step;
}

static char visible(char c)
{
    if (c == '\t')
        return ' ';
    return c >= ' ' && c <= '~' ? c : '?';
}

static void draw_line(int row, size_t position, size_t left)
{
    size_t column = 0;

    if (left > 0 && line_end(position) > position)
        screen_put(row, 0, COLOR_BAR, '<');

    for (; position < size && text[position] != '\n'; position++) {
        bool found = position >= cursor && position - cursor < marked;

        if (column >= left + SCREEN_WIDTH) {
            screen_put(row, SCREEN_WIDTH - 1, COLOR_BAR, '>');
            return;
        }
        if (column > left || (column == left && left == 0))
            screen_put(row, (int)(column - left),
                       found ? COLOR_MARKED : COLOR_NORMAL, visible(text[position]));
        column = column_after(column, text[position]);
    }
}

static void draw_title(size_t column)
{
    char   left[SCREEN_WIDTH]  = " ";
    char   right[SCREEN_WIDTH] = "Line ";
    size_t line                = 1;

    for (size_t i = 0; i < cursor; i++)
        line += text[i] == '\n';

    append_end(left, sizeof(left), path, TITLE_WIDTH);
    if (changed)
        append(left, sizeof(left), " (changed)");
    append_number(right, sizeof(right), line);
    append(right, sizeof(right), ", column ");
    append_number(right, sizeof(right), column + 1);
    screen_bar(0, left, right);
}

/* Draws everything, and returns the next key. */
static int draw_and_read_key(void)
{
    size_t column = column_of(cursor);
    size_t left   = first_column(column + marked);
    size_t line;
    int    cursor_row = TEXT_ROW;

    /* If what we found is too long, then at least show the start. */
    if (left >= column)
        left = first_column(column);

    follow_cursor();
    screen_clear();
    draw_title(column);

    line = top;
    for (int row = TEXT_ROW; row < TEXT_ROW + TEXT_ROWS && line != NO_LINE; row++) {
        if (line <= cursor)
            cursor_row = row;
        draw_line(row, line, left);
        line = next_line(line);
    }
    return dialog_read_key(cursor_row, (int)(column - left));
}

/* Prints why a file can't be opened. */
static bool refuse(const char *before, const char *after)
{
    print(before);
    print(path);
    print(after);
    print("\n");
    return false;
}

/* It would be a pity to find out after typing that a file can't be saved. */
static bool check_new_file(void)
{
    char folder[NAME_SIZE] = "";
    char list[2];

    if (!path_allows(path_name(path)))
        return refuse("", " isn't a name that can be used.");

    append(folder, sizeof(folder), path);
    path_go_up(folder);
    if (list_files(folder, list, sizeof(list)) < 0)
        return refuse("The folder for ", " doesn't exist.");

    dialog_say(COLOR_BAR, "This is a new file.", "", "");
    return true;
}

static bool load(void)
{
    char list[2];
    int  result = read_file(path, text, sizeof(text));

    if (result == NOT_FOUND)
        return check_new_file();
    if (result < 0)
        return list_files(path, list, sizeof(list)) < 0
                   ? refuse("", " can't be read.")
                   : refuse("", " is a folder.");
    if (result > TEXT_SIZE)
        return refuse("", " is too big to edit. 256 KB is the limit.");

    size = (size_t)result;
    for (size_t i = 0; i < size; i++)
        if (text[i] == '\0')
            return refuse("", " isn't a text file.");
    return true;
}

int main(const char *arguments)
{
    if (!path_from_arguments(path, sizeof(path), arguments)) {
        print("That name is too long.\n");
        return 1;
    }
    if (!*path) {
        print("Which file? Try: edit todo.txt\n");
        return 0;
    }
    if (!load())
        return 1;

    dialog_set_keys(" Ctrl+S Save   Ctrl+Q Quit   Ctrl+F Find   "
                    "Ctrl+K Cut line   Ctrl+U Paste");
    while (handle_key(draw_and_read_key()))
        ;
    return 0;
}
