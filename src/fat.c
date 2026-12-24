#include "fat.h"

#include <stddef.h>

#include "disk.h"
#include "heap.h"
#include "lock.h"
#include "string.h"

/*
 * A FAT disk has four parts: a boot sector that describes the rest, the file
 * allocation table, the main folder, and the clusters that hold everything
 * else. For each cluster, the table says which one comes next.
 */
struct boot_sector {
    uint8_t  jump[3];
    char     made_by[8];
    uint16_t bytes_per_sector;
    uint8_t  sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t  table_count;
    uint16_t root_entries;
    uint16_t sectors_16;            /* 0 if it didn't fit */
    uint8_t  media;
    uint16_t sectors_per_table;
    uint16_t geometry[2];
    uint32_t hidden_sectors;
    uint32_t sectors_32;
} __attribute__((packed));

struct partition {
    uint8_t  status;
    uint8_t  first_chs[3];
    uint8_t  type;
    uint8_t  last_chs[3];
    uint32_t first_sector;
    uint32_t sector_count;
} __attribute__((packed));

#define PARTITION_TABLE  446
#define PARTITION_COUNT  4
#define SIGNATURE_OFFSET 510
#define SIGNATURE        0xAA55

/* The number of clusters is what makes it FAT16, and not FAT12 or FAT32. */
#define MIN_CLUSTERS  4085
#define MAX_CLUSTERS  65524
#define FIRST_CLUSTER 2

struct entry {
    char     name[11];
    uint8_t  attributes;
    uint8_t  lowercase;
    uint8_t  times[13];
    uint16_t cluster;
    uint32_t size;
} __attribute__((packed));

#define ENTRIES_PER_SECTOR (SECTOR_SIZE / sizeof(struct entry))

/* A folder can have 65536 entries at most. */
#define MAX_FOLDER_SECTORS (65536 / ENTRIES_PER_SECTOR)

#define ENTRY_END     0x00
#define ENTRY_DELETED 0xE5
#define ENTRY_IS_E5   0x05      /* the name really does start with 0xE5 */

#define ATTRIBUTE_LABEL     0x08
#define ATTRIBUTE_FOLDER    0x10
#define ATTRIBUTE_LONG_NAME 0x0F

#define LOWERCASE_BASE      0x08
#define LOWERCASE_EXTENSION 0x10

/* Long names were added later, as extra entries in front of the real one. */
struct long_entry {
    uint8_t  order;             /* counts down to 1 */
    uint16_t part_1[5];
    uint8_t  attributes;
    uint8_t  type;
    uint8_t  checksum;          /* of the short name it belongs to */
    uint16_t part_2[6];
    uint16_t zero;
    uint16_t part_3[2];
} __attribute__((packed));

#define LONG_FIRST      0x40
#define LONG_ORDER      0x1F
#define LONG_MAX_PIECES 20
#define LONG_PIECE_SIZE 13

/* The long name as far as we've read it. */
struct long_name {
    char    text[FAT_NAME_SIZE];
    int     missing;            /* pieces, or -1 if this isn't a valid name */
    uint8_t checksum;
};

/* Whoever has this is the only one who uses the disk. */
static struct lock lock;

static bool     ready;
static uint32_t sectors_per_cluster;
static uint32_t table_start;
static uint32_t root_start;
static uint32_t root_sectors;
static uint32_t data_start;
static uint32_t cluster_count;

/* Neighbours tend to be in the same part of the table, so keep that around. */
static uint16_t table_sector[SECTOR_SIZE / 2];
static uint32_t table_sector_number;    /* 0 if nothing was read yet */

static bool has_signature(const uint8_t *sector)
{
    return *(const uint16_t *)(sector + SIGNATURE_OFFSET) == SIGNATURE;
}

/* Trusts nothing, since any disk could be plugged in. */
static bool open_volume(uint32_t start)
{
    uint8_t sector[SECTOR_SIZE];

    if (!disk_read(start, 1, sector) || !has_signature(sector))
        return false;

    const struct boot_sector *boot = (const struct boot_sector *)sector;
    uint32_t total = boot->sectors_16 ? boot->sectors_16 : boot->sectors_32;

    if (boot->bytes_per_sector != SECTOR_SIZE ||
        boot->sectors_per_cluster == 0 || boot->reserved_sectors == 0 ||
        boot->table_count == 0 || boot->root_entries == 0 ||
        boot->sectors_per_table == 0 || total > disk_sector_count() - start)
        return false;

    uint32_t root = boot->reserved_sectors +
                    (uint32_t)boot->table_count * boot->sectors_per_table;
    uint32_t root_size = (boot->root_entries + ENTRIES_PER_SECTOR - 1) /
                         ENTRIES_PER_SECTOR;

    if (root + root_size >= total)
        return false;

    uint32_t clusters = (total - root - root_size) / boot->sectors_per_cluster;

    if (clusters < MIN_CLUSTERS || clusters > MAX_CLUSTERS ||
        clusters + FIRST_CLUSTER >
            (uint32_t)boot->sectors_per_table * (SECTOR_SIZE / 2))
        return false;

    sectors_per_cluster = boot->sectors_per_cluster;
    table_start   = start + boot->reserved_sectors;
    root_start    = start + root;
    root_sectors  = root_size;
    data_start    = root_start + root_size;
    cluster_count = clusters;
    return true;
}

enum fat_result fat_init(void)
{
    uint8_t sector[SECTOR_SIZE];

    if (!disk_init())
        return FAT_NO_DISK;

    /* Small disks often start right away, without a partition table. */
    ready = open_volume(0);
    if (!ready && disk_read(0, 1, sector) && has_signature(sector)) {
        const struct partition *partitions =
            (const struct partition *)(sector + PARTITION_TABLE);

        for (int i = 0; i < PARTITION_COUNT && !ready; i++)
            if (partitions[i].type != 0 &&
                partitions[i].first_sector < disk_sector_count())
                ready = open_volume(partitions[i].first_sector);
    }
    return ready ? FAT_OK : FAT_NOT_FAT16;
}

static bool is_cluster(uint32_t cluster)
{
    return cluster >= FIRST_CLUSTER && cluster < cluster_count + FIRST_CLUSTER;
}

static uint32_t cluster_sector(uint32_t cluster)
{
    return data_start + (cluster - FIRST_CLUSTER) * sectors_per_cluster;
}

/* Returns something that isn't a cluster at the end, or if reading fails. */
static uint32_t next_cluster(uint32_t cluster)
{
    uint32_t sector = table_start + cluster / (SECTOR_SIZE / 2);

    if (sector != table_sector_number) {
        table_sector_number = 0;
        if (!disk_read(sector, 1, table_sector))
            return 0;
        table_sector_number = sector;
    }
    return table_sector[cluster % (SECTOR_SIZE / 2)];
}

/* We only have the characters that the screen can show. */
static char to_ascii(uint16_t c)
{
    if (c == 0 || c == 0xFFFF)
        return '\0';
    return c >= ' ' && c < 127 ? (char)c : '?';
}

static char to_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

static void add_long_piece(struct long_name *name, const struct long_entry *piece)
{
    int order = piece->order & LONG_ORDER;

    if (piece->order & LONG_FIRST) {
        name->missing  = order;
        name->checksum = piece->checksum;
        memset(name->text, 0, sizeof(name->text));
    }
    if (order == 0 || order > LONG_MAX_PIECES || order != name->missing ||
        piece->checksum != name->checksum) {
        name->missing = -1;
        return;
    }

    char *to = name->text + (order - 1) * LONG_PIECE_SIZE;

    for (int i = 0; i < 5; i++)
        *to++ = to_ascii(piece->part_1[i]);
    for (int i = 0; i < 6; i++)
        *to++ = to_ascii(piece->part_2[i]);
    for (int i = 0; i < 2; i++)
        *to++ = to_ascii(piece->part_3[i]);
    name->missing--;
}

static uint8_t checksum(const char *short_name)
{
    uint8_t sum = 0;

    for (int i = 0; i < 11; i++)
        sum = (uint8_t)((sum >> 1 | sum << 7) + (uint8_t)short_name[i]);
    return sum;
}

/* Copies part of a short name, up to the spaces that fill it up. */
static char *copy_short(char *to, const char *from, int length, bool lowercase)
{
    while (length > 0 && from[length - 1] == ' ')
        length--;
    for (int i = 0; i < length; i++) {
        char c = to_ascii((uint8_t)from[i]);

        *to++ = lowercase ? to_lower(c) : c;
    }
    return to;
}

static void describe(const struct entry *entry, const struct long_name *name,
                     struct fat_file *file)
{
    file->is_folder = entry->attributes & ATTRIBUTE_FOLDER;
    file->size      = entry->size;
    file->cluster   = entry->cluster;

    if (name->missing == 0 && name->checksum == checksum(entry->name)) {
        memcpy(file->name, name->text, sizeof(file->name));
        return;
    }

    char *end = copy_short(file->name, entry->name, 8,
                           entry->lowercase & LOWERCASE_BASE);

    if ((uint8_t)entry->name[0] == ENTRY_IS_E5)
        file->name[0] = '?';
    if (entry->name[8] != ' ') {
        *end++ = '.';
        end = copy_short(end, entry->name + 8, 3,
                         entry->lowercase & LOWERCASE_EXTENSION);
    }
    *end = '\0';
}

/* Is called for every file. Returns true to stop looking. */
typedef bool visitor(const struct fat_file *file, void *context);

enum walk { GO_ON, STOP, FAILED };

static enum walk walk_sector(uint32_t number, struct long_name *name,
                             visitor *visit, void *context)
{
    struct entry entries[ENTRIES_PER_SECTOR];

    if (!disk_read(number, 1, entries))
        return FAILED;

    for (size_t i = 0; i < ENTRIES_PER_SECTOR; i++) {
        const struct entry *entry = &entries[i];
        struct fat_file     file;

        if (entry->name[0] == ENTRY_END)
            return STOP;
        if ((uint8_t)entry->name[0] == ENTRY_DELETED) {
            name->missing = -1;
            continue;
        }
        if (entry->attributes == ATTRIBUTE_LONG_NAME) {
            add_long_piece(name, (const struct long_entry *)entry);
            continue;
        }

        if (!(entry->attributes & ATTRIBUTE_LABEL)) {
            describe(entry, name, &file);
            if (visit(&file, context))
                return STOP;
        }
        name->missing = -1;
    }
    return GO_ON;
}

static enum fat_result walk_folder(const struct fat_file *folder,
                                   visitor *visit, void *context)
{
    struct long_name name = { .missing = -1 };
    enum walk        walk = GO_ON;

    /* The main folder has its own place on the disk, and calls itself 0. */
    if (folder->cluster == 0) {
        for (uint32_t i = 0; i < root_sectors && walk == GO_ON; i++)
            walk = walk_sector(root_start + i, &name, visit, context);
        return walk == FAILED ? FAT_DAMAGED : FAT_OK;
    }

    /* Count along, because a damaged table could send us in circles. */
    uint32_t cluster = folder->cluster;
    uint32_t sectors = 0;

    while (is_cluster(cluster) && sectors < MAX_FOLDER_SECTORS) {
        for (uint32_t i = 0; i < sectors_per_cluster && walk == GO_ON; i++)
            walk = walk_sector(cluster_sector(cluster) + i, &name, visit,
                               context);
        sectors += sectors_per_cluster;
        if (walk != GO_ON)
            return walk == FAILED ? FAT_DAMAGED : FAT_OK;
        cluster = next_cluster(cluster);
    }
    return cluster >= 0xFFF8 ? FAT_OK : FAT_DAMAGED;
}

struct search {
    const char      *name;      /* not just this name, but the rest of the path */
    size_t           length;
    struct fat_file *result;
    bool             found;
};

static bool compare(const struct fat_file *file, void *context)
{
    struct search *search = context;

    for (size_t i = 0; i < search->length; i++)
        if (to_lower(file->name[i]) != to_lower(search->name[i]))
            return false;
    if (file->name[search->length] != '\0')
        return false;

    *search->result = *file;
    search->found   = true;
    return true;
}

static enum fat_result find(const char *path, struct fat_file *file)
{
    if (!ready)
        return FAT_NO_DISK;

    *file = (struct fat_file){ .is_folder = true };

    for (;;) {
        while (*path == '/')
            path++;
        if (*path == '\0')
            return FAT_OK;
        if (!file->is_folder)
            return FAT_NOT_FOUND;

        struct fat_file folder = *file;
        struct search   search = { .name = path, .result = file };

        while (path[search.length] != '\0' && path[search.length] != '/')
            search.length++;

        enum fat_result result = walk_folder(&folder, compare, &search);

        if (search.found)
            path += search.length;
        else
            return result == FAT_OK ? FAT_NOT_FOUND : result;
    }
}

static bool show_file(const struct fat_file *file, void *context)
{
    void (**show)(const struct fat_file *file) = context;

    (*show)(file);
    return false;
}

enum fat_result fat_list(const char *path,
                         void (*show)(const struct fat_file *file))
{
    struct fat_file folder;

    lock_take(&lock);

    enum fat_result result = find(path, &folder);

    if (result == FAT_OK)
        result = folder.is_folder ? walk_folder(&folder, show_file, &show)
                                  : FAT_IS_FILE;
    lock_release(&lock);
    return result;
}

static bool read_contents(const struct fat_file *file, uint8_t *to)
{
    uint32_t cluster = file->cluster;
    uint32_t left    = file->size;

    while (left > 0) {
        if (!is_cluster(cluster))
            return false;

        uint32_t sector = cluster_sector(cluster);

        for (uint32_t i = 0; i < sectors_per_cluster && left > 0; i++) {
            if (left >= SECTOR_SIZE) {
                if (!disk_read(sector + i, 1, to))
                    return false;
                to   += SECTOR_SIZE;
                left -= SECTOR_SIZE;
            } else {
                uint8_t rest[SECTOR_SIZE];

                if (!disk_read(sector + i, 1, rest))
                    return false;
                memcpy(to, rest, left);
                left = 0;
            }
        }
        cluster = next_cluster(cluster);
    }
    return true;
}

static enum fat_result load(const char *path, void **contents, uint32_t *size)
{
    struct fat_file file;
    enum fat_result result = find(path, &file);

    if (result != FAT_OK)
        return result;
    if (file.is_folder)
        return FAT_IS_FOLDER;

    /* With the largest possible size, adding 1 would give 0. */
    uint8_t *buffer = file.size < UINT32_MAX ? kmalloc(file.size + 1) : NULL;

    if (!buffer)
        return FAT_NO_MEMORY;
    if (!read_contents(&file, buffer)) {
        kfree(buffer);
        return FAT_DAMAGED;
    }

    buffer[file.size] = '\0';
    *contents = buffer;
    *size     = file.size;
    return FAT_OK;
}

enum fat_result fat_load(const char *path, void **contents, uint32_t *size)
{
    lock_take(&lock);

    enum fat_result result = load(path, contents, size);

    lock_release(&lock);
    return result;
}
