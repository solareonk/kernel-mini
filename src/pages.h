#ifndef PAGES_H
#define PAGES_H

#include <stdbool.h>
#include <stdint.h>

#include "multiboot.h"

#define PAGE_SIZE 4096u

/* 3 GB. The addresses above that are for things mapped later on. */
#define MAX_PAGES 0xC0000u

/*
 * Finds out which RAM is free. Call this once, before anything else here. The
 * bootloader's info sits in free RAM too, so page_alloc may overwrite it.
 */
void pages_init(const struct multiboot_info *info);

/* Returns PAGE_SIZE bytes of RAM with old data in them, or NULL if none left. */
void *page_alloc(void);

/* Takes back a page that came from page_alloc. */
void page_free(void *page);

/* Pages are numbered from address 0, so page 1 is at PAGE_SIZE. */
bool page_is_free(uint32_t page);

/* All the pages page_alloc had to give out at the start. */
uint32_t pages_total_count(void);

uint32_t pages_free_count(void);

#endif
