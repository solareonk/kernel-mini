#include "elf.h"

#include <stdbool.h>

#include "pages.h"
#include "string.h"
#include "window.h"

/* ELF is the format that GCC makes. It starts with this header. */
struct elf_header {
    uint32_t magic;
    uint8_t  bits;
    uint8_t  byte_order;
    uint8_t  unused[10];
    uint16_t type;
    uint16_t machine;
    uint32_t version;
    uint32_t start;
    uint32_t segments_offset;
    uint32_t sections_offset;
    uint32_t flags;
    uint16_t header_size;
    uint16_t segment_size;
    uint16_t segment_count;
};

/* And these say which parts of the file go where in memory. */
struct elf_segment {
    uint32_t type;
    uint32_t offset;
    uint32_t address;
    uint32_t physical_address;
    uint32_t size_in_file;
    uint32_t size_in_memory;    /* the rest is filled with zeroes */
    uint32_t flags;
    uint32_t alignment;
};

#define ELF_MAGIC     0x464C457F    /* 0x7F and then "ELF" */
#define ELF_32_BIT    1
#define ELF_LOW_FIRST 1
#define ELF_PROGRAM   2
#define ELF_X86       3

#define SEGMENT_LOAD     1
#define SEGMENT_WRITABLE 0x2

static uint32_t min(uint32_t a, uint32_t b)
{
    return a < b ? a : b;
}

static enum elf_result load_segment(const uint8_t *file, size_t size,
                                    const struct elf_segment *segment,
                                    uint32_t *window)
{
    /* The file may say anything, so check before adding things up. */
    if (segment->offset > size || segment->size_in_file > size - segment->offset ||
        segment->size_in_file > segment->size_in_memory ||
        segment->address < WINDOW_START || segment->address > USER_STACK_GAP ||
        segment->size_in_memory > USER_STACK_GAP - segment->address)
        return ELF_INVALID;

    const uint8_t *from    = file + segment->offset;
    uint32_t       address = segment->address;
    uint32_t       left    = segment->size_in_file;
    uint32_t       end     = address + segment->size_in_memory;

    /* One page at a time, because they can be anywhere in RAM. */
    while (address < end) {
        uint32_t offset = address % PAGE_SIZE;
        uint32_t length = min(left, PAGE_SIZE - offset);
        uint8_t *page   = window_add_page(window, address,
                                          segment->flags & SEGMENT_WRITABLE);

        if (!page)
            return ELF_NO_MEMORY;
        memcpy(page + offset, from, length);
        from    += length;
        left    -= length;
        address += PAGE_SIZE - offset;
    }
    return ELF_OK;
}

enum elf_result elf_load(const void *file, size_t size, uint32_t *window,
                         uint32_t *start)
{
    struct elf_header header;

    if (size < sizeof(header))
        return ELF_INVALID;
    memcpy(&header, file, sizeof(header));

    if (header.magic != ELF_MAGIC || header.bits != ELF_32_BIT ||
        header.byte_order != ELF_LOW_FIRST || header.type != ELF_PROGRAM ||
        header.machine != ELF_X86 ||
        header.segment_size != sizeof(struct elf_segment) ||
        header.segments_offset > size ||
        header.segment_count >
            (size - header.segments_offset) / sizeof(struct elf_segment))
        return ELF_INVALID;

    const uint8_t *segments = (const uint8_t *)file + header.segments_offset;

    for (int i = 0; i < header.segment_count; i++) {
        struct elf_segment segment;

        memcpy(&segment, segments + i * sizeof(segment), sizeof(segment));
        if (segment.type != SEGMENT_LOAD)
            continue;

        enum elf_result result = load_segment(file, size, &segment, window);

        if (result != ELF_OK)
            return result;
    }

    *start = header.start;
    return window_allows(window, header.start, 1, false) ? ELF_OK : ELF_INVALID;
}
