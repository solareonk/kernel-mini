#include "files.h"

#include <stddef.h>

#include "fat.h"
#include "heap.h"
#include "input.h"
#include "vga.h"

static void explain(const char *path, enum fat_result result)
{
    if (result == FAT_NO_DISK) {
        print("There is no FAT16 disk.\n");
        return;
    }
    if (result == FAT_NOT_FOUND) {
        print("There is no ");
        print(path);
        print(" on the disk.\n");
        return;
    }
    if (result == FAT_NO_PARENT) {
        print("The folder for ");
        print(path);
        print(" doesn't exist.\n");
        return;
    }
    if (result == FAT_FULL) {
        print("There is no room left on the disk.\n");
        return;
    }

    print(path);
    switch (result) {
    case FAT_IS_FOLDER:
        print(" is a folder.\n");
        break;
    case FAT_IS_FILE:
        print(" is a file, not a folder.\n");
        break;
    case FAT_BAD_NAME:
        print(" isn't a name that can be used.\n");
        break;
    case FAT_EXISTS:
        print(" already exists.\n");
        break;
    case FAT_NOT_EMPTY:
        print(" isn't empty.\n");
        break;
    case FAT_NO_MEMORY:
        print(" is too big to fit in memory.\n");
        break;
    default:
        print(" can't be used. The disk may be damaged.\n");
        break;
    }
}

void *files_load(const char *path, uint32_t *size)
{
    void           *contents = NULL;
    enum fat_result result   = fat_load(path, &contents, size);

    if (result != FAT_OK)
        explain(path, result);
    return contents;
}

bool files_exist(const char *path)
{
    uint32_t        size;
    enum fat_result result = fat_read(path, NULL, 0, &size);

    return result != FAT_NO_DISK && result != FAT_NOT_FOUND;
}

/* If a command only needs one path, spaces are fine without quotes too. */
static char *only_path(char *arguments)
{
    return *arguments == '"' ? take_word(&arguments) : arguments;
}

static void show_file(const struct fat_file *file, void *context)
{
    (void)context;

    /* Like everywhere else, a dot in front means it's not worth showing. */
    if (file->name[0] == '.')
        return;

    print_padded(file->name, 23);
    if (file->is_folder) {
        print(" folder\n");
        return;
    }
    print(" ");
    print_dec(file->size);
    print(file->size == 1 ? " byte\n" : " bytes\n");
}

void files_ls(char *arguments)
{
    const char     *path   = only_path(arguments);
    enum fat_result result = fat_list(path, show_file, NULL);

    if (result != FAT_OK)
        explain(*path ? path : "The main folder", result);
}

void files_cat(char *arguments)
{
    const char *path = only_path(arguments);
    uint32_t    size;

    if (*path == '\0') {
        print("cat needs the name of a file.\n");
        return;
    }

    char *text = files_load(path, &size);

    if (!text)
        return;
    print_text(text, size);
    finish_line();
    kfree(text);
}

void files_write(char *arguments)
{
    const char *path   = take_word(&arguments);
    uint32_t    length = 0;

    if (*path == '\0' || *arguments == '\0') {
        print("write needs the name of a file and some text.\n");
        return;
    }

    /* The line ends here, so there is room for this instead of the 0. */
    while (arguments[length])
        length++;
    arguments[length++] = '\n';

    enum fat_result result = fat_write(path, arguments, length);

    if (result != FAT_OK) {
        explain(path, result);
        return;
    }
    print("Saved ");
    print_dec(length);
    print(" bytes to ");
    print(path);
    print(".\n");
}

void files_cp(char *arguments)
{
    const char *from = take_word(&arguments);
    const char *to   = only_path(arguments);
    uint32_t    size;

    if (*from == '\0' || *to == '\0') {
        print("cp needs the names of two files.\n");
        return;
    }

    void *contents = files_load(from, &size);

    if (!contents)
        return;

    enum fat_result result = fat_write(to, contents, size);

    kfree(contents);
    if (result != FAT_OK) {
        explain(to, result);
        return;
    }
    print("Copied ");
    print(from);
    print(" to ");
    print(to);
    print(".\n");
}

/* For commands that change one thing, and then say what they did. */
static void change(const char *path, enum fat_result (*function)(const char *),
                   const char *done)
{
    enum fat_result result = function(path);

    if (result != FAT_OK) {
        explain(path, result);
        return;
    }
    print(done);
    print(path);
    print(".\n");
}

void files_rm(char *arguments)
{
    const char *path = only_path(arguments);

    if (*path)
        change(path, fat_delete, "Removed ");
    else
        print("rm needs the name of a file or an empty folder.\n");
}

void files_mkdir(char *arguments)
{
    const char *path = only_path(arguments);

    if (*path)
        change(path, fat_make_folder, "Made ");
    else
        print("mkdir needs a name for the folder.\n");
}
