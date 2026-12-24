#ifndef PAGING_H
#define PAGING_H

#include <stdbool.h>
#include <stdint.h>

/* What the lowest bits of a page table entry mean. */
#define PAGE_PRESENT  0x1u
#define PAGE_WRITABLE 0x2u
#define PAGE_READONLY 0x0u
#define PAGE_USER     0x4u

/* RAM never goes past 3 GB, so there's room for these above it. */
#define STACKS_START 0xC0000000u
#define HEAP_START   0xD0000000u
#define HEAP_END     0xE0000000u

/*
 * Turns on paging. Addresses stay the same as before, but only memory the
 * kernel has a use for can be reached, and its code can't be overwritten.
 * Needs the page allocator.
 */
void paging_init(void);

/* Whether there's enough RAM to allocate and map this many pages in a row. */
bool paging_has_room(uint32_t pages);

/* Makes a page from page_alloc reachable at another address as well. */
void paging_map(uint32_t address, void *page);

/* Undoes paging_map and returns the page. */
void *paging_unmap(uint32_t address);

/* Shows the memory of a program, or none if this is NULL. See window.h. */
void paging_set_window(const uint32_t *window);

#endif
