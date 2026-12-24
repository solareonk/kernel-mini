#include "paging.h"

#include "pages.h"
#include "panic.h"
#include "string.h"
#include "window.h"

#define SCREEN_MEMORY 0xB8000u

/*
 * The CPU looks up every address in two steps. The top 10 bits pick an entry
 * in the directory, which points to a table. The next 10 bits pick an entry in
 * that table, which points to a page. The last 12 are the offset in the page.
 */
#define ENTRIES 1024

#define CR0_PAGING        0x80000000u
#define CR0_WRITE_PROTECT 0x00010000u   /* read-only applies to the kernel too */

/* From the linker script. Code and constants come first, then writable data. */
extern const char kernel_start[];
extern const char kernel_writable_start[];
extern const char kernel_end[];

/* From boot.S. */
extern const char boot_stack_guard[];

/* Starts out as all zeroes, so nothing is mapped yet. */
static uint32_t directory[ENTRIES] __attribute__((aligned(PAGE_SIZE)));

static void map_page(uint32_t address, uint32_t page, uint32_t access);

/* Finds the table entry for an address, and adds the table if needed. */
static uint32_t *entry_for(uint32_t address)
{
    uint32_t *entry = &directory[address >> 22];

    if (!(*entry & PAGE_PRESENT)) {
        uint32_t *table = page_alloc();

        if (!table)
            panic("Not enough memory for the page tables.");
        memset(table, 0, PAGE_SIZE);
        *entry = (uint32_t)table | PAGE_PRESENT | PAGE_WRITABLE;

        /* It isn't a free page anymore, so paging_init won't map it for us. */
        map_page((uint32_t)table, (uint32_t)table, PAGE_WRITABLE);
    }

    uint32_t *table = (uint32_t *)(*entry & ~(PAGE_SIZE - 1));

    return &table[(address / PAGE_SIZE) % ENTRIES];
}

static void map_page(uint32_t address, uint32_t page, uint32_t access)
{
    *entry_for(address) = page | access | PAGE_PRESENT;
}

/* Makes RAM reachable at the address it already has. */
static void map_range(const char *start, const char *end, uint32_t access)
{
    for (uint32_t address = (uint32_t)start; address < (uint32_t)end;
         address += PAGE_SIZE)
        map_page(address, address, access);
}

static void load_directory(void)
{
    __asm__ volatile("mov %0, %%cr3" : : "r"(directory) : "memory");
}

void paging_init(void)
{
    map_page(SCREEN_MEMORY, SCREEN_MEMORY, PAGE_WRITABLE);
    map_range(kernel_start, kernel_writable_start, PAGE_READONLY);
    map_range(kernel_writable_start, kernel_end, PAGE_WRITABLE);
    *entry_for((uint32_t)boot_stack_guard) = 0;

    for (uint32_t page = 0; page < MAX_PAGES; page++)
        if (page_is_free(page))
            map_page(page * PAGE_SIZE, page * PAGE_SIZE, PAGE_WRITABLE);

    uint32_t cr0;

    load_directory();
    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= CR0_PAGING | CR0_WRITE_PROTECT;
    __asm__ volatile("mov %0, %%cr0" : : "r"(cr0) : "memory");
}

bool paging_has_room(uint32_t pages)
{
    /* Each table covers ENTRIES pages, and both ends may need one more. */
    return pages + pages / ENTRIES + 2 <= pages_free_count();
}

void paging_map(uint32_t address, void *page)
{
    map_page(address, (uint32_t)page, PAGE_WRITABLE);
}

void *paging_unmap(uint32_t address)
{
    uint32_t *entry = entry_for(address);
    uint32_t  page  = *entry & ~(PAGE_SIZE - 1);

    *entry = 0;
    /* The CPU remembers recent lookups, so tell it to forget this one. */
    __asm__ volatile("invlpg (%0)" : : "r"(address) : "memory");
    return (void *)page;
}

void paging_set_window(const uint32_t *window)
{
    uint32_t *entry = &directory[WINDOW_START >> 22];
    uint32_t  value = window ? (uint32_t)window | PAGE_PRESENT | PAGE_WRITABLE |
                                   PAGE_USER
                             : 0;

    if (*entry != value) {
        *entry = value;
        /* This makes the CPU forget its recent lookups, all of them. */
        load_directory();
    }
}
