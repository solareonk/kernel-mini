/*
 * Puts files on a disk image for the kernel, and makes the image if there isn't
 * one yet:
 *
 *     mkdisk disk.img folder file...
 *
 * What's in a folder ends up in the main folder of the disk. Files that were
 * changed in the kernel are left alone. The FAT code comes straight from the
 * kernel, so this file has to provide what it expects from the rest of it.
 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../src/disk.h"
#include "../src/fat.h"
#include "../src/folder.h"
#include "../src/heap.h"
#include "../src/lock.h"

/* A new image has 32 MB, but only takes up as much space as what is on it. */
#define NEW_SECTORS         65536
#define SECTORS_PER_CLUSTER 4
#define SECTORS_PER_TABLE   64
#define TABLE_COUNT         2
#define ROOT_ENTRIES        512
#define HARD_DISK           0xF8

static const char *image_name;
static int         image;
static uint32_t    sector_count;

static _Noreturn void fail(const char *name, const char *problem)
{
    fprintf(stderr, "mkdisk: %s %s\n", name, problem);
    exit(1);
}

bool disk_init(void)
{
    return true;
}

uint32_t disk_sector_count(void)
{
    return sector_count;
}

bool disk_read(uint32_t sector, uint32_t count, void *buffer)
{
    size_t size = (size_t)count * SECTOR_SIZE;

    return pread(image, buffer, size, (off_t)sector * SECTOR_SIZE) ==
           (ssize_t)size;
}

bool disk_write(uint32_t sector, uint32_t count, const void *buffer)
{
    size_t size = (size_t)count * SECTOR_SIZE;

    return pwrite(image, buffer, size, (off_t)sector * SECTOR_SIZE) ==
           (ssize_t)size;
}

bool disk_flush(void)
{
    return true;
}

void *kmalloc(size_t size)
{
    return malloc(size);
}

void kfree(void *address)
{
    free(address);
}

/* Nobody else is here. */
void lock_take(struct lock *lock)
{
    lock->taken = true;
}

void lock_release(struct lock *lock)
{
    lock->taken = false;
}

static void put_16(uint8_t *to, uint32_t value)
{
    to[0] = (uint8_t)value;
    to[1] = (uint8_t)(value >> 8);
}

static void put_32(uint8_t *to, uint32_t value)
{
    put_16(to, value);
    put_16(to + 2, value >> 16);
}

static void make_boot_sector(uint8_t *sector)
{
    static const uint8_t jump[] = { 0xEB, 0x3C, 0x90 };

    memcpy(sector, jump, sizeof(jump));
    memcpy(sector + 3, "MKDISK  ", 8);
    put_16(sector + 11, SECTOR_SIZE);
    sector[13] = SECTORS_PER_CLUSTER;
    put_16(sector + 14, 1);             /* the boot sector itself */
    sector[16] = TABLE_COUNT;
    put_16(sector + 17, ROOT_ENTRIES);
    sector[21] = HARD_DISK;
    put_16(sector + 22, SECTORS_PER_TABLE);
    put_16(sector + 24, 63);            /* a geometry that nothing uses */
    put_16(sector + 26, 255);
    put_32(sector + 32, NEW_SECTORS);
    sector[36] = 0x80;                  /* the first hard disk */
    sector[38] = 0x29;                  /* the next three are there */
    put_32(sector + 39, 0x19800101);
    memcpy(sector + 43, "KERNEL-MINI", 11);
    memcpy(sector + 54, "FAT16   ", 8);
    put_16(sector + 510, 0xAA55);
}

static void make_file_system(void)
{
    uint8_t boot[SECTOR_SIZE]  = { 0 };
    uint8_t table[SECTOR_SIZE] = { 0 };
    bool    ok = ftruncate(image, (off_t)NEW_SECTORS * SECTOR_SIZE) == 0;

    /* The first two clusters don't exist, and have these in their place. */
    put_16(table, 0xFF00 | HARD_DISK);
    put_16(table + 2, 0xFFFF);
    make_boot_sector(boot);
    for (uint32_t i = 0; i < TABLE_COUNT; i++)
        ok = ok && disk_write(1 + i * SECTORS_PER_TABLE, 1, table);
    if (!ok || !disk_write(0, 1, boot))
        fail(image_name, strerror(errno));
}

static void open_image(void)
{
    struct flock everything = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
    struct stat  info;

    image = open(image_name, O_RDWR | O_CREAT, 0644);
    if (image < 0 || fstat(image, &info) != 0)
        fail(image_name, strerror(errno));

    /* QEMU has a lock on the image too, for as long as the kernel runs. */
    if (fcntl(image, F_SETLK, &everything) != 0)
        fail(image_name, "is in use. Turn off the kernel that's using it first.");

    if (info.st_size == 0) {
        make_file_system();
        info.st_size = (off_t)NEW_SECTORS * SECTOR_SIZE;
    }
    sector_count = (uint32_t)(info.st_size / SECTOR_SIZE);
    if (fat_init() != FAT_OK)
        fail(image_name, "isn't a FAT16 disk, so nothing was changed.");
}

static void check(const char *path, enum fat_result result)
{
    if (result == FAT_FULL)
        fail(path, "doesn't fit on the disk.");
    if (result != FAT_OK)
        fail(path, "can't be saved. The disk image may be damaged.");
}

static uint8_t *read_host_file(const char *path, uint32_t *size)
{
    FILE       *file = fopen(path, "rb");
    struct stat info;

    if (!file || fstat(fileno(file), &info) != 0)
        fail(path, strerror(errno));
    if (info.st_size > INT32_MAX)
        fail(path, "is too big.");

    uint8_t *data = malloc((size_t)info.st_size + 1);

    *size = (uint32_t)info.st_size;
    if (!data || fread(data, 1, *size, file) != *size)
        fail(path, "can't be read.");
    fclose(file);
    return data;
}

static bool has_contents(const char *path, const uint8_t *data, uint32_t size)
{
    void    *old;
    uint32_t old_size;

    if (fat_load(path, &old, &old_size) != FAT_OK)
        return false;

    bool same = old_size == size && memcmp(old, data, size) == 0;

    free(old);
    return same;
}

static void keep(const char *path)
{
    printf("Kept %s, because it was changed in the kernel.\n", path);
}

/* Both paths are on the disk. The folder is where the file goes, or went. */
static void copy_file(const char *from, const char *to, const char *name,
                      uint32_t folder)
{
    struct item     item;
    uint32_t        size;
    uint8_t        *data   = read_host_file(from, &size);
    enum fat_result result = folder_find(folder, name, strlen(name), &item);

    if (result == FAT_OK && !item.file.is_folder && has_contents(to, data, size)) {
        /* Nothing to do. */
    } else if (result == FAT_OK &&
               (item.file.is_folder || item.entry.attributes & ATTRIBUTE_CHANGED)) {
        keep(to);
    } else {
        check(to, fat_write(to, data, size));

        /* It's the same as ours again, so this doesn't count as a change. */
        check(to, folder_find(folder, name, strlen(name), &item));
        item.entry.attributes &= (uint8_t)~ATTRIBUTE_CHANGED;
        check(to, folder_update(&item));
    }
    free(data);
}

static void copy_folder(const char *from, const char *to, uint32_t folder);

static void copy_subfolder(const char *from, const char *to, const char *name,
                           uint32_t folder)
{
    struct item     item;
    enum fat_result result = folder_find(folder, name, strlen(name), &item);

    if (result == FAT_OK && !item.file.is_folder) {
        keep(to);
        return;
    }
    if (result == FAT_NOT_FOUND) {
        check(to, fat_make_folder(to));
        result = folder_find(folder, name, strlen(name), &item);
    }
    check(to, result);
    copy_folder(from, to, item.entry.cluster);
}

static void copy(const char *from, const char *to, const char *name,
                 uint32_t folder)
{
    struct stat info;

    if (stat(from, &info) != 0)
        fail(from, strerror(errno));
    if (!folder_allows(name, strlen(name)))
        fprintf(stderr, "Skipped %s, because of its name.\n", from);
    else if (S_ISDIR(info.st_mode))
        copy_subfolder(from, to, name, folder);
    else if (S_ISREG(info.st_mode))
        copy_file(from, to, name, folder);
}

static void join(char *path, const char *folder, const char *name)
{
    if (snprintf(path, PATH_MAX, "%s%s%s", folder, *folder ? "/" : "", name) >=
        PATH_MAX)
        fail(name, "has a path that is too long.");
}

static void copy_folder(const char *from, const char *to, uint32_t folder)
{
    DIR           *files = opendir(from);
    struct dirent *file;

    if (!files)
        fail(from, strerror(errno));
    while ((file = readdir(files))) {
        char from_path[PATH_MAX];
        char to_path[PATH_MAX];

        if (file->d_name[0] == '.')
            continue;
        join(from_path, from, file->d_name);
        join(to_path, to, file->d_name);
        copy(from_path, to_path, file->d_name, folder);
    }
    closedir(files);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "Usage: mkdisk image [folder or file]...\n");
        return 1;
    }

    image_name = argv[1];
    open_image();
    for (int i = 2; i < argc; i++) {
        const char *slash = strrchr(argv[i], '/');
        const char *name  = slash ? slash + 1 : argv[i];
        struct stat info;

        if (stat(argv[i], &info) != 0)
            fail(argv[i], strerror(errno));
        if (S_ISDIR(info.st_mode))
            copy_folder(argv[i], "", MAIN_FOLDER);
        else
            copy(argv[i], name, name, MAIN_FOLDER);
    }
    if (close(image) != 0)
        fail(image_name, strerror(errno));
    return 0;
}
