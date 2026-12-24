#include "volume.h"

#include <stddef.h>

#include "disk.h"
#include "string.h"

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

#define ROOT_ENTRY_SIZE 32

/* The number of clusters is what makes it FAT16, and not FAT12 or FAT32. */
#define MIN_CLUSTERS  4085
#define MAX_CLUSTERS  65524
#define FIRST_CLUSTER 2

/* What the table says about a cluster, if it isn't the number of the next. */
#define CLUSTER_FREE 0
#define CLUSTER_LAST 0xFFF8     /* or anything above it */
#define NEW_LAST     0xFFFF

#define CLUSTERS_PER_SECTOR (SECTOR_SIZE / sizeof(uint16_t))

static uint32_t sectors_per_cluster;
static uint32_t table_start;
static uint32_t table_count;    /* there are copies in case one gets damaged */
static uint32_t sectors_per_table;
static uint32_t root_start;
static uint32_t root_sectors;
static uint32_t data_start;
static uint32_t cluster_count;

/* Neighbours tend to be in the same part of the table, so keep that around. */
static uint16_t table_sector[CLUSTERS_PER_SECTOR];
static uint32_t table_sector_number;    /* 0 if there is nothing in it */
static bool     table_sector_changed;

/* All clusters before this one are in use, so it's where to look for more. */
static uint32_t maybe_free = FIRST_CLUSTER;

static bool has_signature(const uint8_t *sector)
{
    return *(const uint16_t *)(sector + SIGNATURE_OFFSET) == SIGNATURE;
}

/* Trusts nothing, since any disk could be plugged in. */
static bool open_at(uint32_t start)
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
    uint32_t root_size = (boot->root_entries * ROOT_ENTRY_SIZE +
                          SECTOR_SIZE - 1) / SECTOR_SIZE;

    if (root + root_size >= total)
        return false;

    uint32_t clusters = (total - root - root_size) / boot->sectors_per_cluster;

    if (clusters < MIN_CLUSTERS || clusters > MAX_CLUSTERS ||
        clusters + FIRST_CLUSTER >
            boot->sectors_per_table * CLUSTERS_PER_SECTOR)
        return false;

    sectors_per_cluster = boot->sectors_per_cluster;
    table_start         = start + boot->reserved_sectors;
    table_count         = boot->table_count;
    sectors_per_table   = boot->sectors_per_table;
    root_start          = start + root;
    root_sectors        = root_size;
    data_start          = root_start + root_size;
    cluster_count       = clusters;
    return true;
}

bool volume_open(void)
{
    uint8_t sector[SECTOR_SIZE];

    /* Small disks often start right away, without a partition table. */
    if (open_at(0))
        return true;
    if (!disk_read(0, 1, sector) || !has_signature(sector))
        return false;

    const struct partition *partitions =
        (const struct partition *)(sector + PARTITION_TABLE);

    for (int i = 0; i < PARTITION_COUNT; i++)
        if (partitions[i].type != 0 &&
            partitions[i].first_sector < disk_sector_count() &&
            open_at(partitions[i].first_sector))
            return true;
    return false;
}

uint32_t volume_cluster_size(void)
{
    return sectors_per_cluster * SECTOR_SIZE;
}

static bool is_cluster(uint32_t cluster)
{
    return cluster >= FIRST_CLUSTER && cluster < cluster_count + FIRST_CLUSTER;
}

static uint32_t cluster_sector(uint32_t cluster)
{
    return data_start + (cluster - FIRST_CLUSTER) * sectors_per_cluster;
}

/* If this fails the disk is broken, and the changes are lost. */
static bool save_table_sector(void)
{
    if (!table_sector_changed)
        return true;

    table_sector_changed = false;
    for (uint32_t i = 0; i < table_count; i++) {
        if (!disk_write(table_sector_number + i * sectors_per_table, 1,
                        table_sector)) {
            table_sector_number = 0;
            return false;
        }
    }
    return true;
}

/* Returns the place in the table for a cluster, or NULL if reading fails. */
static uint16_t *find_in_table(uint32_t cluster)
{
    uint32_t sector = table_start + cluster / CLUSTERS_PER_SECTOR;

    if (sector != table_sector_number) {
        if (!save_table_sector())
            return NULL;
        table_sector_number = 0;
        if (!disk_read(sector, 1, table_sector))
            return NULL;
        table_sector_number = sector;
    }
    return &table_sector[cluster % CLUSTERS_PER_SECTOR];
}

/* Returns something that isn't a cluster at the end, or if reading fails. */
static uint32_t next_cluster(uint32_t cluster)
{
    const uint16_t *next = find_in_table(cluster);

    return next ? *next : CLUSTER_FREE;
}

static bool set_next(uint32_t cluster, uint32_t value)
{
    uint16_t *next = find_in_table(cluster);

    if (!next)
        return false;
    *next = (uint16_t)value;
    table_sector_changed = true;
    return true;
}

void chain_open(struct chain *chain, uint32_t cluster)
{
    *chain = (struct chain){ .cluster = cluster };
}

void chain_open_main(struct chain *chain)
{
    *chain = (struct chain){ .is_main = true };
}

uint32_t chain_next(struct chain *chain)
{
    if (chain->is_main)
        return chain->index < root_sectors ? root_start + chain->index++ : 0;

    if (chain->index == sectors_per_cluster) {
        chain->cluster = next_cluster(chain->cluster);
        chain->index   = 0;
    }
    if (!is_cluster(chain->cluster))
        return 0;
    return cluster_sector(chain->cluster) + chain->index++;
}

bool chain_is_complete(const struct chain *chain)
{
    return chain->is_main || chain->cluster >= CLUSTER_LAST;
}

/* Finds a free cluster and marks it as the last one of a chain. */
static enum fat_result take_cluster(uint32_t *cluster)
{
    for (; is_cluster(maybe_free); maybe_free++) {
        uint16_t *next = find_in_table(maybe_free);

        if (!next)
            return FAT_DAMAGED;
        if (*next == CLUSTER_FREE) {
            *next    = NEW_LAST;
            *cluster = maybe_free++;
            table_sector_changed = true;
            return FAT_OK;
        }
    }
    return FAT_FULL;
}

enum fat_result chain_create(uint32_t count, uint32_t *first)
{
    uint32_t last = 0;

    *first = 0;
    for (; count > 0; count--) {
        uint32_t        cluster;
        enum fat_result result = take_cluster(&cluster);

        if (result == FAT_OK && last != 0 && !set_next(last, cluster))
            result = FAT_DAMAGED;
        if (result != FAT_OK) {
            chain_free(*first);
            return result;
        }

        if (last == 0)
            *first = cluster;
        last = cluster;
    }
    return FAT_OK;
}

static bool fill_with_zeroes(uint32_t cluster)
{
    static const uint8_t zeroes[SECTOR_SIZE];

    for (uint32_t i = 0; i < sectors_per_cluster; i++)
        if (!disk_write(cluster_sector(cluster) + i, 1, zeroes))
            return false;
    return true;
}

enum fat_result chain_grow(uint32_t first)
{
    if (!is_cluster(first))
        return FAT_DAMAGED;

    uint32_t last = first;
    uint32_t next = next_cluster(last);

    for (uint32_t i = 0; is_cluster(next) && i < cluster_count; i++) {
        last = next;
        next = next_cluster(last);
    }
    if (next < CLUSTER_LAST)
        return FAT_DAMAGED;

    uint32_t        added;
    enum fat_result result = chain_create(1, &added);

    if (result != FAT_OK)
        return result;

    /* In this order, or old data could show up as part of the chain. */
    return fill_with_zeroes(added) && disk_flush() && set_next(last, added)
               ? FAT_OK : FAT_DAMAGED;
}

bool chain_free(uint32_t cluster)
{
    while (is_cluster(cluster)) {
        uint32_t next = next_cluster(cluster);

        if (!set_next(cluster, CLUSTER_FREE))
            return false;
        if (cluster < maybe_free)
            maybe_free = cluster;
        cluster = next;
    }
    return true;
}

bool chain_save(void)
{
    return save_table_sector();
}
