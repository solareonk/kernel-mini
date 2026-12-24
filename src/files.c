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

    print(path);
    switch (result) {
    case FAT_IS_FOLDER:
        print(" is a folder.\n");
        break;
    case FAT_IS_FILE:
        print(" is a file, not a folder.\n");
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

/* If a command only needs one path, spaces are fine without quotes too. */
static char *only_path(char *arguments)
{
    return *arguments == '"' ? take_word(&arguments) : arguments;
}

static void show_file(const struct fat_file *file)
{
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
    enum fat_result result = fat_list(path, show_file);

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
