#ifndef FOLDER_H
#define FOLDER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "fat.h"

/*
 * What is in a folder: a list of entries, 32 bytes each. See volume.h for the
 * layout of the rest of the disk. A folder is known by its first cluster, and
 * the main folder is 0.
 */
#define MAIN_FOLDER 0

struct entry {
    char     name[11];
    uint8_t  attributes;
    uint8_t  lowercase;
    uint8_t  created_tenths;
    uint16_t created_time;
    uint16_t created_date;
    uint16_t used_date;
    uint16_t cluster_high;          /* only for FAT32 */
    uint16_t changed_time;
    uint16_t changed_date;
    uint16_t cluster;
    uint32_t size;
} __attribute__((packed));

#define ATTRIBUTE_LABEL     0x08
#define ATTRIBUTE_FOLDER    0x10
#define ATTRIBUTE_CHANGED   0x20    /* since something else last looked at it */
#define ATTRIBUTE_LONG_NAME 0x0F

/* A name takes up to 21 entries, and those can be spread over 3 sectors. */
#define PLACE_SECTORS 3

/* Where to find entries that belong together. */
struct place {
    uint32_t sectors[PLACE_SECTORS];
    size_t   first;                 /* in the first sector */
    size_t   count;
};

/* A file or folder, the way it is on the disk. */
struct item {
    struct fat_file file;
    struct entry    entry;
    struct place    place;
};

/* Is called for every item. Returns true to stop. */
typedef bool item_visitor(const struct item *item, void *context);

enum fat_result folder_walk(uint32_t folder, item_visitor *visit, void *context);

/* The name ends after this many characters, or at a 0. */
enum fat_result folder_find(uint32_t folder, const char *name, size_t length,
                            struct item *item);

/* Whether a new file could have this name. */
bool folder_allows(const char *name, size_t length);

/* Adds an entry. The name in it gets filled in. */
enum fat_result folder_add(uint32_t folder, const char *name, size_t length,
                           struct entry *entry);

/* Writes back the entry of an item. */
enum fat_result folder_update(const struct item *item);

enum fat_result folder_remove(const struct item *item);

/* Fills in the "." and ".." that every folder starts with. */
void folder_add_links(struct entry *entries, uint32_t folder, uint32_t parent);

/* An entry for something new, without a name. */
struct entry folder_new_entry(uint8_t attributes, uint32_t cluster,
                              uint32_t size);

#endif
