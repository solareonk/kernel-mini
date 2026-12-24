#ifndef WINDOW_H
#define WINDOW_H

#include <stdbool.h>
#include <stdint.h>

/*
 * A window is the memory of one program: 4 MB that always starts at the same
 * address. It's exactly what one page table covers, so that's all a window is.
 */
#define WINDOW_START 0xE0000000u
#define WINDOW_END   0xE0400000u

/* The stack is at the end, and the gap below it is never mapped. */
#define USER_STACK_BOTTOM (WINDOW_END - 0x4000)
#define USER_STACK_GAP    (USER_STACK_BOTTOM - 0x10000)

/* Returns an empty window, or NULL if there's no memory for it. */
uint32_t *window_create(void);

/* Frees the window and everything in it. No task may be using it. */
void window_destroy(uint32_t *window);

/*
 * Makes sure there is a page at an address, filled with zeroes if it's new.
 * Returns where the kernel can reach it, or NULL if there's no memory left.
 */
void *window_add_page(uint32_t *window, uint32_t address, bool writable);

/* Whether the program itself could use all of these bytes. */
bool window_allows(const uint32_t *window, uint32_t address, uint32_t size,
                   bool writing);

#endif
