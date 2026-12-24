#include "fat.h"

#include <stddef.h>

#include "disk.h"
#include "folder.h"
#include "heap.h"
#include "lock.h"
#include "string.h"
#include "volume.h"

/* Whoever has this is the only one who uses the disk. */
static struct lock lock;

static bool ready;

enum fat_result fat_init(void)
{
    if (!disk_init())
        return FAT_NO_DISK;
    ready = volume_open();
    return ready ? FAT_OK : FAT_NOT_FAT16;
}

/* What a path leads to. If that doesn't exist, the rest says where it'd go. */
struct target {
    uint32_t    folder;
    const char *name;
    size_t      length;     /* 0 for the main folder itself */
    bool        exists;
    struct item item;
};

static enum fat_result follow(const char *path, struct target *target)
{
    if (!ready)
        return FAT_NO_DISK;

    *target = (struct target){ .exists = true };
    target->item.file.is_folder = true;
    target->item.entry.cluster  = MAIN_FOLDER;

    for (;;) {
        while (*path == '/')
            path++;
        if (*path == '\0')
            return FAT_OK;
        if (!target->exists || !target->item.file.is_folder)
            return FAT_NO_PARENT;

        target->folder = target->item.entry.cluster;
        target->name   = path;
        while (*path != '\0' && *path != '/')
            path++;
        target->length = (size_t)(path - target->name);

        enum fat_result result = folder_find(target->folder, target->name,
                                             target->length, &target->item);

        if (result != FAT_OK && result != FAT_NOT_FOUND)
            return result;
        target->exists = result == FAT_OK;
    }
}

/* For when it has to exist, and it doesn't matter which part of it doesn't. */
static enum fat_result find(const char *path, struct target *target)
{
    enum fat_result result = follow(path, target);

    if (result == FAT_NO_PARENT || (result == FAT_OK && !target->exists))
        return FAT_NOT_FOUND;
    return result;
}

struct listing {
    void (*show)(const struct fat_file *file, void *context);
    void  *context;
};

static bool show_item(const struct item *item, void *context)
{
    const struct listing *listing = context;

    listing->show(&item->file, listing->context);
    return false;
}

enum fat_result fat_list(const char *path,
                         void (*show)(const struct fat_file *file,
                                      void *context),
                         void *context)
{
    struct listing listing = { .show = show, .context = context };
    struct target  target;

    lock_take(&lock);

    enum fat_result result = find(path, &target);

    if (result == FAT_OK)
        result = target.item.file.is_folder
                     ? folder_walk(target.item.entry.cluster, show_item,
                                   &listing)
                     : FAT_IS_FILE;
    lock_release(&lock);
    return result;
}

static enum fat_result read_contents(uint32_t cluster, uint8_t *to, uint32_t size)
{
    struct chain chain;

    chain_open(&chain, cluster);
    while (size > 0) {
        uint8_t  rest[SECTOR_SIZE];
        uint32_t part   = size < SECTOR_SIZE ? size : SECTOR_SIZE;
        uint32_t sector = chain_next(&chain);

        if (sector == 0 ||
            !disk_read(sector, 1, part == SECTOR_SIZE ? to : rest))
            return FAT_DAMAGED;
        if (part < SECTOR_SIZE)
            memcpy(to, rest, part);
        to   += part;
        size -= part;
    }
    return FAT_OK;
}

static enum fat_result find_file(const char *path, struct target *target)
{
    enum fat_result result = find(path, target);

    return result == FAT_OK && target->item.file.is_folder ? FAT_IS_FOLDER
                                                           : result;
}

static enum fat_result load(const char *path, void **contents, uint32_t *size)
{
    struct target   target;
    enum fat_result result = find_file(path, &target);

    if (result != FAT_OK)
        return result;
    *size = target.item.file.size;

    /* With the largest possible size, adding 1 would give 0. */
    uint8_t *buffer = *size < UINT32_MAX ? kmalloc(*size + 1) : NULL;

    if (!buffer)
        return FAT_NO_MEMORY;
    result = read_contents(target.item.entry.cluster, buffer, *size);
    if (result != FAT_OK) {
        kfree(buffer);
        return result;
    }

    buffer[*size] = '\0';
    *contents = buffer;
    return FAT_OK;
}

enum fat_result fat_load(const char *path, void **contents, uint32_t *size)
{
    lock_take(&lock);

    enum fat_result result = load(path, contents, size);

    lock_release(&lock);
    return result;
}

enum fat_result fat_read(const char *path, void *buffer, uint32_t buffer_size,
                         uint32_t *size)
{
    struct target target;

    lock_take(&lock);

    enum fat_result result = find_file(path, &target);

    if (result == FAT_OK) {
        *size  = target.item.file.size;
        result = read_contents(target.item.entry.cluster, buffer,
                               *size < buffer_size ? *size : buffer_size);
    }
    lock_release(&lock);
    return result;
}

static bool write_sectors(uint32_t cluster, const uint8_t *from, uint32_t size)
{
    struct chain chain;

    chain_open(&chain, cluster);
    while (size > 0) {
        uint8_t  rest[SECTOR_SIZE] = { 0 };
        uint32_t part   = size < SECTOR_SIZE ? size : SECTOR_SIZE;
        uint32_t sector = chain_next(&chain);

        if (part < SECTOR_SIZE)
            memcpy(rest, from, part);
        if (sector == 0 ||
            !disk_write(sector, 1, part == SECTOR_SIZE ? from : rest))
            return false;
        from += part;
        size -= part;
    }
    return true;
}

/*
 * Puts data in new clusters. Until a folder mentions them they don't belong to
 * anything, so whatever happens in the meantime, no file is ever half written.
 */
static enum fat_result write_contents(const void *data, uint32_t size,
                                      uint32_t *cluster)
{
    uint32_t        unit   = volume_cluster_size();
    enum fat_result result = chain_create(size / unit + (size % unit != 0),
                                          cluster);

    if (result == FAT_OK && !(write_sectors(*cluster, data, size) &&
                              chain_save() && disk_flush()))
        result = FAT_DAMAGED;
    return result;
}

/* The last step of every change: free the clusters that nothing uses now. */
static enum fat_result clean_up(uint32_t cluster)
{
    return disk_flush() && chain_free(cluster) && chain_save() ? FAT_OK
                                                               : FAT_DAMAGED;
}

static enum fat_result replace(struct item *item, uint32_t cluster, uint32_t size)
{
    uint32_t old = item->entry.cluster;

    item->entry.cluster     = (uint16_t)cluster;
    item->entry.size        = size;
    item->entry.attributes |= ATTRIBUTE_CHANGED;

    enum fat_result result = folder_update(item);

    return result == FAT_OK ? clean_up(old) : result;
}

static enum fat_result add(const struct target *target, uint8_t attributes,
                           uint32_t cluster, uint32_t size)
{
    struct entry    entry  = folder_new_entry(attributes, cluster, size);
    enum fat_result result = folder_add(target->folder, target->name,
                                        target->length, &entry);

    if (result == FAT_OK)
        return clean_up(0);
    if (result == FAT_FULL)
        clean_up(cluster);
    return result;
}

static enum fat_result write(const char *path, const void *data, uint32_t size)
{
    struct target   target;
    uint32_t        cluster;
    enum fat_result result = follow(path, &target);

    if (result != FAT_OK)
        return result;
    if (target.length > 0 && target.item.file.is_folder && target.exists)
        return FAT_IS_FOLDER;
    if (!target.exists || target.length == 0)
        if (!folder_allows(target.name, target.length))
            return FAT_BAD_NAME;

    result = write_contents(data, size, &cluster);
    if (result != FAT_OK)
        return result;
    return target.exists ? replace(&target.item, cluster, size)
                         : add(&target, ATTRIBUTE_CHANGED, cluster, size);
}

enum fat_result fat_write(const char *path, const void *data, uint32_t size)
{
    lock_take(&lock);

    enum fat_result result = write(path, data, size);

    lock_release(&lock);
    return result;
}

static enum fat_result make_folder(const char *path)
{
    struct target   target;
    uint32_t        cluster;
    enum fat_result result = follow(path, &target);

    if (result != FAT_OK)
        return result;
    if (target.length > 0 && target.exists)
        return FAT_EXISTS;
    if (!folder_allows(target.name, target.length))
        return FAT_BAD_NAME;

    result = chain_create(1, &cluster);
    if (result != FAT_OK)
        return result;

    uint32_t     size  = volume_cluster_size();
    struct entry *data = kmalloc(size);

    if (!data) {
        chain_free(cluster);
        return FAT_NO_MEMORY;
    }
    memset(data, 0, size);
    folder_add_links(data, cluster, target.folder);
    if (!(write_sectors(cluster, (const uint8_t *)data, size) && chain_save() &&
          disk_flush()))
        result = FAT_DAMAGED;
    kfree(data);
    return result == FAT_OK ? add(&target, ATTRIBUTE_FOLDER, cluster, 0) : result;
}

enum fat_result fat_make_folder(const char *path)
{
    lock_take(&lock);

    enum fat_result result = make_folder(path);

    lock_release(&lock);
    return result;
}

/* Every folder has a link to itself and to the folder it's in. */
static bool is_link(const struct item *item)
{
    return strcmp(item->file.name, ".") == 0 ||
           strcmp(item->file.name, "..") == 0;
}

static bool is_something(const struct item *item, void *context)
{
    bool *found = context;

    *found = !is_link(item);
    return *found;
}

static enum fat_result delete(const char *path)
{
    struct target   target;
    bool            has_items = false;
    enum fat_result result    = find(path, &target);

    if (result != FAT_OK)
        return result;
    if (target.length == 0 || is_link(&target.item))
        return FAT_BAD_NAME;

    if (target.item.file.is_folder)
        result = folder_walk(target.item.entry.cluster, is_something, &has_items);
    if (result != FAT_OK)
        return result;
    if (has_items)
        return FAT_NOT_EMPTY;

    result = folder_remove(&target.item);
    return result == FAT_OK ? clean_up(target.item.entry.cluster) : result;
}

enum fat_result fat_delete(const char *path)
{
    lock_take(&lock);

    enum fat_result result = delete(path);

    lock_release(&lock);
    return result;
}

void fat_finish(void)
{
    lock_take(&lock);
    if (ready)
        disk_flush();
}
