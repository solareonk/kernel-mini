#ifndef PAGES_H
#define PAGES_H

#include <stdint.h>

#include "multiboot.h"

#define PAGE_SIZE 4096u

/*
 * Finds out which RAM is free. Call this once, before anything else here. The
 * bootloader's info sits in free RAM too, so page_alloc may overwrite it.
 */
void pages_init(const struct multiboot_info *info);

/* Returns PAGE_SIZE bytes of RAM with old data in them, or NULL if none left. */
void *page_alloc(void);

/* Takes back a page that came from page_alloc. */
void page_free(void *page);

uint32_t pages_free_count(void);

#endif
