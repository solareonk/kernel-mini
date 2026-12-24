#include "heap.h"

#include <stdbool.h>
#include <stdint.h>

#include "interrupts.h"
#include "pages.h"
#include "paging.h"
#include "panic.h"

#define ALIGNMENT 16

/* Unlikely values, so that a header with anything else in it is damaged. */
#define IN_USE 0x5AFEB10C
#define FREE   0xF4EEB10C

/*
 * The heap is one row of blocks, each with this header in front of it. The
 * state comes first because that's what writing past the previous block hits.
 */
struct block {
    uint32_t      state;
    size_t        size;         /* without the header */
    struct block *previous;
    struct block *next;
};

static struct block *first;
static struct block *last;
static size_t used;

/* Everything from HEAP_START up to here is mapped. */
static uint32_t heap_end = HEAP_START;

static bool is_intact(const struct block *block)
{
    return block->state == IN_USE || block->state == FREE;
}

static bool is_free(const struct block *block)
{
    return block && block->state == FREE;
}

static void add_after(struct block *previous, struct block *block, size_t size)
{
    block->state    = FREE;
    block->size     = size;
    block->previous = previous;
    block->next     = previous ? previous->next : NULL;

    if (block->next)
        block->next->previous = block;
    else
        last = block;
    if (previous)
        previous->next = block;
    else
        first = block;
}

/* Swallows the next block, header and all. */
static void merge_with_next(struct block *block)
{
    struct block *next = block->next;

    block->size += sizeof(*next) + next->size;
    block->next  = next->next;
    if (block->next)
        block->next->previous = block;
    else
        last = block;
    next->state = 0;    /* so that freeing it again gets noticed */
}

/* Makes the last block a free one of at least this size. */
static bool grow(size_t size)
{
    bool     extend = is_free(last);
    size_t   needed = extend ? size - last->size : size + sizeof(struct block);
    uint32_t pages  = (needed + PAGE_SIZE - 1) / PAGE_SIZE;
    uint32_t start  = heap_end;

    if (pages > (HEAP_END - heap_end) / PAGE_SIZE || !paging_has_room(pages))
        return false;

    for (; pages > 0; pages--) {
        paging_map(heap_end, page_alloc());
        heap_end += PAGE_SIZE;
    }

    if (extend)
        last->size += heap_end - start;
    else
        add_after(last, (struct block *)start,
                  heap_end - start - sizeof(struct block));
    return true;
}

/* Gives back the pages that only the last, free block was using. */
static void shrink(void)
{
    uint32_t start = (uint32_t)(last + 1);
    uint32_t keep  = (start + ALIGNMENT + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

    while (heap_end > keep) {
        heap_end -= PAGE_SIZE;
        page_free(paging_unmap(heap_end));
    }
    last->size = heap_end - start;
}

static struct block *find_free(size_t size)
{
    for (struct block *block = first; block; block = block->next) {
        if (!is_intact(block))
            panic("kmalloc: the heap is damaged.");
        if (block->state == FREE && block->size >= size)
            return block;
    }
    return NULL;
}

void *kmalloc(size_t size)
{
    if (size == 0 || size > HEAP_END - HEAP_START)
        return NULL;
    size = (size + ALIGNMENT - 1) & ~(size_t)(ALIGNMENT - 1);

    uint32_t      flags = disable_interrupts();
    struct block *block = find_free(size);

    if (!block && grow(size))
        block = last;
    if (block) {
        /* Keep what's left as a block of its own, unless it's just a crumb. */
        if (block->size >= size + sizeof(struct block) + ALIGNMENT) {
            struct block *rest = (struct block *)((char *)(block + 1) + size);

            add_after(block, rest, block->size - size - sizeof(*rest));
            block->size = size;
        }
        block->state = IN_USE;
        used += block->size;
    }

    restore_interrupts(flags);
    return block ? block + 1 : NULL;
}

void kfree(void *address)
{
    if (!address)
        return;

    uint32_t      flags = disable_interrupts();
    struct block *block = (struct block *)address - 1;

    if ((uint32_t)address % ALIGNMENT != 0 ||
        (uint32_t)block < HEAP_START || (uint32_t)address >= heap_end)
        panic("kfree: not a block from kmalloc.");
    if (block->state != IN_USE)
        panic("kfree: this block is not in use.");
    if (block->next && !is_intact(block->next))
        panic("kfree: something wrote past the end of this block.");

    used -= block->size;
    block->state = FREE;

    if (is_free(block->next))
        merge_with_next(block);
    if (is_free(block->previous)) {
        block = block->previous;
        merge_with_next(block);
    }
    if (block == last)
        shrink();

    restore_interrupts(flags);
}

size_t heap_used(void)
{
    return used;
}
