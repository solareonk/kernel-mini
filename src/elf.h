#ifndef ELF_H
#define ELF_H

#include <stddef.h>
#include <stdint.h>

enum elf_result {
    ELF_OK,
    ELF_INVALID,
    ELF_NO_MEMORY,
};

/*
 * Copies a program from its file into a window, and finds out where it starts.
 * If this fails, there may be pages in the window already.
 */
enum elf_result elf_load(const void *file, size_t size, uint32_t *window,
                         uint32_t *start);

#endif
