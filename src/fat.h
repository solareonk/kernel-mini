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
    FAT_DAMAGED,        /* or the disk itself doesn't respond */
    FAT_NO_MEMORY,
};

struct fat_file {
    char     name[FAT_NAME_SIZE];
    bool     is_folder;
    uint32_t size;
    uint32_t cluster;   /* where the contents start */
};

/* Looks for a FAT16 file system. Without one, the rest gives FAT_NO_DISK. */
enum fat_result fat_init(void);

/*
 * Finds a file or folder by its path, like "notes/todo.txt". Capitals don't
 * matter. An empty path is the main folder.
 */
enum fat_result fat_find(const char *path, struct fat_file *file);

/* Calls show for everything in a folder. */
enum fat_result fat_list(const struct fat_file *folder,
                         void (*show)(const struct fat_file *file));

/*
 * Reads a whole file into memory, with a 0 after it. Pass the result to kfree
 * when you're done with it.
 */
enum fat_result fat_read(const struct fat_file *file, void **contents);

#endif
