#ifndef VOLUME_H
#define VOLUME_H

#include <stdbool.h>
#include <stdint.h>

#include "fat.h"

/*
 * A FAT disk has four parts: a boot sector that describes the rest, the file
 * allocation table, the main folder, and the clusters that hold everything
 * else. For each cluster, the table says which one comes next, so every file
 * and folder is a chain of clusters.
 *
 * This file knows about clusters, folder.h about what is in a folder, and fat.h
 * puts the two together. Only fat.c should be used by the rest of the kernel.
 */

/* Looks for a FAT16 file system on the disk. */
bool volume_open(void);

uint32_t volume_cluster_size(void);

/* Goes through the sectors of a chain. The main folder isn't in a cluster. */
struct chain {
    uint32_t cluster;
    uint32_t index;         /* of the next sector in this cluster */
    bool     is_main;
};

void chain_open(struct chain *chain, uint32_t cluster);
void chain_open_main(struct chain *chain);

/* Returns the number of the next sector, or 0 if there are no more. */
uint32_t chain_next(struct chain *chain);

/* Whether it's really over, and not just damaged. */
bool chain_is_complete(const struct chain *chain);

/*
 * Changes to the table stay in memory until chain_save, or until another part
 * of the table is needed.
 */

/* Takes free clusters and puts them in a chain. If this fails, none are used. */
enum fat_result chain_create(uint32_t cluster_count, uint32_t *first);

/* Adds one cluster, full of zeroes, at the end of a chain. */
enum fat_result chain_grow(uint32_t first);

/* Gives back a whole chain. Does nothing if there isn't one. */
bool chain_free(uint32_t first);

bool chain_save(void);

#endif
