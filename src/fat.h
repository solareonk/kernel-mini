#ifndef FAT_H
#define FAT_H

#include <stdbool.h>
#include <stdint.h>

/* A long name comes in 20 pieces of 13 characters at most. */
#define FAT_NAME_SIZE (20 * 13 + 1)

enum fat_result {
    FAT_OK,
    FAT_NO_DISK,
    FAT_NOT_FAT16,
    FAT_NOT_FOUND,
    FAT_IS_FOLDER,
    FAT_IS_FILE,
    FAT_NO_PARENT,      /* the folder it should go in doesn't exist */
    FAT_BAD_NAME,
    FAT_EXISTS,
    FAT_NOT_EMPTY,
    FAT_FULL,
    FAT_DAMAGED,        /* or the disk itself doesn't respond */
    FAT_NO_MEMORY,
};

struct fat_file {
    char     name[FAT_NAME_SIZE];
    bool     is_folder;
    uint32_t size;
};

/* Looks for a FAT16 file system. Without one, the rest gives FAT_NO_DISK. */
enum fat_result fat_init(void);

/*
 * All of these take a path, like "notes/todo.txt". Capitals don't matter, and
 * an empty path is the main folder. Any task can use them at any time.
 */

/* Calls show for everything in a folder. It can't use the disk itself. */
enum fat_result fat_list(const char *path,
                         void (*show)(const struct fat_file *file,
                                      void *context),
                         void *context);

/*
 * Reads a whole file into memory, with a 0 after it. Pass the contents to kfree
 * when you're done with them.
 */
enum fat_result fat_load(const char *path, void **contents, uint32_t *size);

/* Reads as much as fits into a buffer, and tells how big the file really is. */
enum fat_result fat_read(const char *path, void *buffer, uint32_t buffer_size,
                         uint32_t *size);

/*
 * Creates a file, or replaces what was in it. If the power fails halfway, the
 * old contents are still there.
 */
enum fat_result fat_write(const char *path, const void *data, uint32_t size);

enum fat_result fat_make_folder(const char *path);

/* Deletes a file or an empty folder. */
enum fat_result fat_delete(const char *path);

/*
 * Waits until nobody is using the disk, and keeps it that way. For when the
 * computer is about to turn off.
 */
void fat_finish(void);

#endif
