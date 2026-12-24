#ifndef PAGING_H
#define PAGING_H

/*
 * Turns on paging. Addresses stay the same as before, but only memory the
 * kernel has a use for can be reached, and its code can't be overwritten.
 * Needs the page allocator.
 */
void paging_init(void);

#endif
