#include "pages.h"

#include <stddef.h>

#include "interrupts.h"
#include "panic.h"

/* The linker script puts this right after everything the kernel uses. */
extern const char kernel_end[];

/*
 * One bit per page, set when the page is free. The map starts out as all
 * zeroes, so nothing is handed out unless the memory map says it's RAM.
 */
static uint32_t free_map[MAX_PAGES / 32];
static uint32_t free_count;
static uint32_t total_count;

/* No word before this one has a free page, so searches can start here. */
static uint32_t search_start;

bool page_is_free(uint32_t page)
{
    return free_map[page / 32] & (1u << (page % 32));
}

static void set_free(uint32_t page)
{
    if (page_is_free(page))
        return;
    free_map[page / 32] |= 1u << (page % 32);
    free_count++;
}

static void set_used(uint32_t page)
{
    if (!page_is_free(page))
        return;
    free_map[page / 32] &= ~(1u << (page % 32));
    free_count--;
}

/* The first page after the kernel. */
static uint32_t first_usable_page(void)
{
    return ((uint32_t)kernel_end + PAGE_SIZE - 1) / PAGE_SIZE;
}

/* Rounds inward: a page that is only partly RAM can't be used. */
static void add_region(uint64_t base, uint64_t end)
{
    uint64_t last = end / PAGE_SIZE;

    for (uint64_t page = (base + PAGE_SIZE - 1) / PAGE_SIZE;
         page < last && page < MAX_PAGES; page++)
        set_free((uint32_t)page);
}

/* Rounds outward: a page that is only partly reserved can't be used either. */
static void remove_region(uint64_t base, uint64_t end)
{
    uint64_t last = (end + PAGE_SIZE - 1) / PAGE_SIZE;

    for (uint64_t page = base / PAGE_SIZE;
         page < last && page < MAX_PAGES; page++)
        set_used((uint32_t)page);
}

/* Regions may overlap, so this runs once to add RAM and once to remove. */
static void read_memory_map(const struct multiboot_info *info, bool adding)
{
    uint32_t address = info->mmap_addr;

    while (address < info->mmap_addr + info->mmap_length) {
        const struct multiboot_mmap_entry *entry =
            (const struct multiboot_mmap_entry *)address;
        bool     available = entry->type == MULTIBOOT_MEMORY_AVAILABLE;
        uint64_t end       = entry->base + entry->length;

        if (adding && available)
            add_region(entry->base, end);
        else if (!adding && !available)
            remove_region(entry->base, end);

        address += entry->size + sizeof(entry->size);
    }
}

void pages_init(const struct multiboot_info *info)
{
    if (!(info->flags & MULTIBOOT_HAS_MEMORY_MAP))
        panic("The bootloader didn't provide a memory map.");

    read_memory_map(info, true);
    read_memory_map(info, false);

    /* Below the kernel there is BIOS data and screen memory. Leave it alone. */
    for (uint32_t page = 0; page < first_usable_page(); page++)
        set_used(page);

    total_count = free_count;
}

static void *take_first_free(void)
{
    for (uint32_t i = search_start; i < MAX_PAGES / 32; i++) {
        if (free_map[i] == 0)
            continue;

        uint32_t page = i * 32 + (uint32_t)__builtin_ctz(free_map[i]);

        search_start = i;
        set_used(page);
        return (void *)(page * PAGE_SIZE);
    }

    search_start = MAX_PAGES / 32;
    return NULL;
}

void *page_alloc(void)
{
    uint32_t flags = disable_interrupts();
    void    *page  = take_first_free();

    restore_interrupts(flags);
    return page;
}

void page_free(void *address)
{
    uint32_t page  = (uint32_t)address / PAGE_SIZE;
    uint32_t flags = disable_interrupts();

    if ((uint32_t)address % PAGE_SIZE != 0)
        panic("page_free: not the start of a page.");
    if (page < first_usable_page() || page >= MAX_PAGES)
        panic("page_free: this page is off limits.");
    if (page_is_free(page))
        panic("page_free: this page is not in use.");

    set_free(page);
    if (page / 32 < search_start)
        search_start = page / 32;

    restore_interrupts(flags);
}

uint32_t pages_total_count(void)
{
    return total_count;
}

uint32_t pages_free_count(void)
{
    return free_count;
}
