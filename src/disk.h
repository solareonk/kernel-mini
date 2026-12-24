#ifndef DISK_H
#define DISK_H

#include <stdbool.h>
#include <stdint.h>

#define SECTOR_SIZE 512

/* Looks for the first hard disk. Returns false if there isn't one. */
bool disk_init(void);

uint32_t disk_sector_count(void);

/*
 * Reads whole sectors. Returns false if they don't exist or can't be read.
 * There is no locking, so only one task should use the disk: the shell.
 */
bool disk_read(uint32_t sector, uint32_t count, void *buffer);

#endif
