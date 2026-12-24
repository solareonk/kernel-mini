#include "window.h"

#include <stddef.h>

#include "pages.h"
#include "paging.h"
#include "string.h"

#define ENTRIES ((WINDOW_END - WINDOW_START) / PAGE_SIZE)

uint32_t *window_create(void)
{
    uint32_t *window = page_alloc();

    if (window)
        memset(window, 0, PAGE_SIZE);
    return window;
}

void window_destroy(uint32_t *window)
{
    for (uint32_t i = 0; i < ENTRIES; i++)
        if (window[i] & PAGE_PRESENT)
            page_free((void *)(window[i] & ~(PAGE_SIZE - 1)));
    page_free(window);
}

void *window_add_page(uint32_t *window, uint32_t address, bool writable)
{
    uint32_t *entry = &window[(address - WINDOW_START) / PAGE_SIZE];

    if (!(*entry & PAGE_PRESENT)) {
        void *page = page_alloc();

        if (!page)
            return NULL;
        /* It may still hold something that is none of the program's business. */
        memset(page, 0, PAGE_SIZE);
        *entry = (uint32_t)page | PAGE_PRESENT | PAGE_USER;
    }
    if (writable)
        *entry |= PAGE_WRITABLE;
    return (void *)(*entry & ~(PAGE_SIZE - 1));
}

bool window_allows(const uint32_t *window, uint32_t address, uint32_t size,
                   bool writing)
{
    uint32_t needed = PAGE_PRESENT | PAGE_USER | (writing ? PAGE_WRITABLE : 0);

    /* Written like this because address + size could wrap around. */
    if (address < WINDOW_START || address >= WINDOW_END ||
        size > WINDOW_END - address)
        return false;

    uint32_t first = (address - WINDOW_START) / PAGE_SIZE;
    uint32_t end   = (address - WINDOW_START + size + PAGE_SIZE - 1) / PAGE_SIZE;

    for (uint32_t i = first; i < end; i++)
        if ((window[i] & needed) != needed)
            return false;
    return true;
}
