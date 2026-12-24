#ifndef DISK_H
#define DISK_H

#include <stdbool.h>
#include <stdint.h>

#define SECTOR_SIZE 512

/* Looks for the first hard disk. Returns false if there isn't one. */
bool disk_init(void);

uint32_t disk_sector_count(void);

/*
 * These work with whole sectors, and return false if they don't exist or if the
 * disk has a problem. Only one task at a time may use the disk, and fat.c takes
 * care of that.
 */
bool disk_read(uint32_t sector, uint32_t count, void *buffer);
bool disk_write(uint32_t sector, uint32_t count, const void *buffer);

/*
 * A disk may keep what it got in its own memory for a while, and write it in
 * any order. This waits until all of it is really there.
 */
bool disk_flush(void);

#endif
