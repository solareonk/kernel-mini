#include "dialog.h"
#include "lib.h"
#include "path.h"
#include "screen.h"
#include "text.h"

/* Shows what is on the disk, one folder at a time. */

#define PATH_SIZE 1024
#define LIST_SIZE (256 * 1024)
#define MAX_ITEMS 8192

/* Between the title and the bottom row. */
#define LIST_ROW  1
#define LIST_ROWS 22

#define TITLE_WIDTH 40

/* The kernel cuts off the arguments of a program after this. */
#define MAX_ARGUMENTS 255

struct item {
    const char *name;
    bool        is_folder;
};

static char        folder[PATH_SIZE];       /* empty for the main folder */
static char        list[LIST_SIZE];         /* all the names are in here */
static struct item items[MAX_ITEMS];
static size_t      count;
static bool        complete;                /* or there are even more */
static size_t      selected;
static size_t      first;                   /* the one at the top */

/* There is always room to add a name to the folder. */
static char path[PATH_SIZE + NAME_SIZE];

/* Below 0 if a comes before b. Capitals don't matter. */
static int compare_names(const char *a, const char *b)
{
    while (*a && to_lower(*a) == to_lower(*b)) {
        a++;
        b++;
    }
    return (unsigned char)to_lower(*a) - (unsigned char)to_lower(*b);
}

/* Folders come first. */
static bool comes_before(struct item a, struct item b)
{
    if (a.is_folder != b.is_folder)
        return a.is_folder;
    return compare_names(a.name, b.name) < 0;
}

/* Shell sort: first moves items over big steps, so few small ones remain. */
static void sort(void)
{
    for (size_t step = count / 2; step > 0; step /= 2) {
        for (size_t i = step; i < count; i++) {
            struct item item = items[i];
            size_t      to   = i;

            for (; to >= step && comes_before(item, items[to - step]); to -= step)
                items[to] = items[to - step];
            items[to] = item;
        }
    }
}

/* The name ends at end. Files that start with a dot are better left alone. */
static void add_item(char *name, char *end)
{
    bool is_folder = end > name && end[-1] == '/';

    if (*name == '.')
        return;
    end[is_folder ? -1 : 0] = '\0';
    if (count == MAX_ITEMS)
        complete = false;
    else
        items[count++] = (struct item){ name, is_folder };
}

/* Reads what is in the folder. Returns the result of list_files. */
static int load(void)
{
    int   result = list_files(folder, list, sizeof(list));
    char *name   = list;

    count = 0;
    if (result < 0)
        return result;
    complete = result < LIST_SIZE;

    /* If the list was cut off, the last name has no '\n' and doesn't count. */
    for (char *c = list; *c; c++) {
        if (*c == '\n') {
            *c = '\0';
            add_item(name, c);
            name = c + 1;
        }
    }
    sort();
    return result;
}

/* Selects an item by its name, if it's there. */
static void select_name(const char *name)
{
    for (size_t i = 0; i < count; i++)
        if (compare_names(items[i].name, name) == 0)
            selected = i;
}

static void copy_name(char *to, const char *name)
{
    *to = '\0';
    append(to, NAME_SIZE, name);
}

_Noreturn static void give_up(void)
{
    print("The main folder can't be read.\n");
    exit(1);
}

/* Something may have changed. Stays at the same item, or close to it. */
static void reload(void)
{
    char name[NAME_SIZE] = "";

    if (selected < count)
        copy_name(name, items[selected].name);

    /* If the folder itself is gone, go to where it was. */
    while (load() < 0) {
        if (!*folder)
            give_up();
        copy_name(name, path_name(folder));
        path_go_up(folder);
    }
    if (selected >= count)
        selected = count > 0 ? count - 1 : 0;
    select_name(name);
}

static void go_up(void)
{
    char name[NAME_SIZE];

    if (!*folder)
        return;
    copy_name(name, path_name(folder));
    path_go_up(folder);
    count = selected = first = 0;
    reload();
    select_name(name);
}

/* The name is a copy, because reading the next folder overwrites the list. */
static void go_into(const char *name)
{
    size_t length = strlen(folder);

    if (!path_add(folder, sizeof(folder), name)) {
        folder[length] = '\0';
        dialog_say(COLOR_ERROR, "", name, " is too deep to open.");
        return;
    }
    if (load() < 0) {
        folder[length] = '\0';
        dialog_say(COLOR_ERROR, "", name, " can't be opened.");
        reload();
        select_name(name);
        return;
    }
    selected = first = 0;
}

/* Fills in the path of something in this folder. */
static void set_path(const char *name)
{
    path[0] = '\0';
    append(path, sizeof(path), folder);
    path_add(path, sizeof(path), name);
}

/* The normal screen is back now. Leave it there until it has been read. */
static void wait_for_key(void)
{
    print("\nPress a key to go back.\n");
    read_key();
}

static void edit(const char *name)
{
    char arguments[MAX_ARGUMENTS + 1] = "\"";

    if (!append(arguments, sizeof(arguments), path) ||
        !append(arguments, sizeof(arguments), "\"")) {
        dialog_say(COLOR_ERROR, "The path of ", name,
                   " is too long to open it.");
        return;
    }

    /* If this didn't go well, there is a message about it. */
    if (run("edit", arguments) != 0)
        wait_for_key();
    reload();
}

/* Every program starts with these four characters. */
static bool is_program(const char *start, int size)
{
    return size >= 4 && start[0] == 0x7F && start[1] == 'E' &&
           start[2] == 'L' && start[3] == 'F';
}

static void open_file(const char *name)
{
    char start[4];

    set_path(name);

    int size = read_file(path, start, sizeof(start));

    if (size < 0) {
        dialog_say(COLOR_ERROR, "", name, " can't be read.");
        reload();
    } else if (is_program(start, size)) {
        run(path, "");
        wait_for_key();
        reload();
    } else {
        edit(name);
    }
}

static void open_selected(void)
{
    char name[NAME_SIZE];

    if (selected >= count)
        return;
    copy_name(name, items[selected].name);
    if (items[selected].is_folder)
        go_into(name);
    else
        open_file(name);
}

static void explain_delete(const char *name, bool is_folder)
{
    char start[2];

    if (is_folder && list_files(path, start, sizeof(start)) > 0)
        dialog_say(COLOR_ERROR, "", name, " isn't empty.");
    else
        dialog_say(COLOR_ERROR, "", name, " can't be deleted.");
}

static void delete_selected(void)
{
    char name[NAME_SIZE];

    if (selected >= count)
        return;
    copy_name(name, items[selected].name);

    int key = dialog_ask("Delete ", name, "? Y or N");

    if (key != 'y' && key != 'Y')
        return;

    set_path(name);
    if (delete_file(path) == 0)
        dialog_say(COLOR_BAR, "Deleted ", name, ".");
    else
        explain_delete(name, items[selected].is_folder);
    reload();
}

static void make_file(void)
{
    char name[NAME_SIZE] = "";
    char start[1];

    if (!dialog_read_text("Name of the new file: ", name, sizeof(name)))
        return;
    if (!path_allows(name)) {
        dialog_say(COLOR_ERROR, "", name, " isn't a name that can be used.");
        return;
    }

    set_path(name);
    if (read_file(path, start, sizeof(start)) != NOT_FOUND)
        dialog_say(COLOR_ERROR, "", name, " already exists.");
    else
        edit(name);
    select_name(name);
}

static void select_previous(size_t distance)
{
    selected -= selected < distance ? selected : distance;
}

static void select_next(size_t distance)
{
    selected += distance;
    if (selected >= count)
        selected = count > 0 ? count - 1 : 0;
}

/* Returns false if it's time to go. */
static bool handle_key(int key)
{
    switch (key) {
    case KEY_UP:
        select_previous(1);
        break;
    case KEY_DOWN:
        select_next(1);
        break;
    case KEY_PAGE_UP:
        select_previous(LIST_ROWS);
        break;
    case KEY_PAGE_DOWN:
        select_next(LIST_ROWS);
        break;
    case KEY_HOME:
        select_previous(count);
        break;
    case KEY_END:
        select_next(count);
        break;
    case '\n':
        open_selected();
        break;
    case '\b':
        go_up();
        break;
    case KEY_DELETE:
        delete_selected();
        break;
    case 'n':
    case 'N':
        make_file();
        break;
    case KEY_CONTROL('c'):
        dialog_say(COLOR_BAR, "Press Q to leave.", "", "");
        break;
    case 'q':
    case 'Q':
    case KEY_CONTROL('q'):
        return false;
    }
    return true;
}

static void draw_title(void)
{
    char left[SCREEN_WIDTH]  = " ";
    char right[SCREEN_WIDTH] = "";

    append_end(left, sizeof(left), *folder ? folder : "The main folder",
               TITLE_WIDTH);
    if (!complete)
        append(right, sizeof(right), "the first ");
    append_number(right, sizeof(right), count);
    append(right, sizeof(right), count == 1 ? " item" : " items");
    screen_bar(0, left, right);
}

static void draw_item(int row, size_t i)
{
    char    line[SCREEN_WIDTH + 1] = " ";
    uint8_t color = items[i].is_folder ? COLOR_BRIGHT : COLOR_NORMAL;

    append(line, sizeof(line), items[i].name);
    if (items[i].is_folder)
        append(line, sizeof(line), "/");
    screen_text(row, 0, SCREEN_WIDTH, i == selected ? COLOR_MARKED : color, line);
}

/* Draws everything, and returns the next key. */
static int draw_and_read_key(void)
{
    if (first > selected)
        first = selected;
    if (first + LIST_ROWS <= selected)
        first = selected - LIST_ROWS + 1;

    screen_clear();
    draw_title();
    for (int row = 0; row < LIST_ROWS && first + (size_t)row < count; row++)
        draw_item(LIST_ROW + row, first + (size_t)row);
    if (count == 0)
        screen_text(LIST_ROW, 0, SCREEN_WIDTH, COLOR_NORMAL,
                    " This folder is empty. Press N to make a file.");

    /* The selected item is easy to see, so there's no need for a cursor. */
    return dialog_read_key(-1, -1);
}

/* Slashes at both ends make no difference, and look messy in the title. */
static void trim_slashes(char *text)
{
    size_t start  = 0;
    size_t length = strlen(text);

    while (length > 0 && text[length - 1] == '/')
        text[--length] = '\0';
    while (text[start] == '/')
        start++;
    memmove(text, text + start, length - start + 1);
}

/* Prints why we can't start in this folder. */
static void refuse(int result)
{
    char start[1];

    if (!*folder)
        give_up();
    if (result == NOT_FOUND) {
        print("There is no ");
        print(folder);
        print(" on the disk.\n");
        return;
    }
    print(folder);
    print(read_file(folder, start, sizeof(start)) >= 0
              ? " is a file, not a folder.\n"
              : " can't be read.\n");
}

int main(const char *arguments)
{
    if (!path_from_arguments(folder, sizeof(folder), arguments)) {
        print("That name is too long.\n");
        return 1;
    }
    trim_slashes(folder);

    int result = load();

    if (result < 0) {
        refuse(result);
        return 1;
    }

    dialog_set_keys(" Enter Open   Backspace Go up   N New file   "
                    "Del Delete   Q Quit");
    while (handle_key(draw_and_read_key()))
        ;
    return 0;
}
