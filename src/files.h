#ifndef FILES_H
#define FILES_H

#include <stdbool.h>
#include <stdint.h>

/* The commands that work with files. They get what was typed after the name. */
void files_ls(char *arguments);
void files_cat(char *arguments);
void files_write(char *arguments);
void files_cp(char *arguments);
void files_rm(char *arguments);
void files_mkdir(char *arguments);

/*
 * Reads a whole file for a command. If that fails, this says why and returns
 * NULL. Pass the result to kfree when you're done with it.
 */
void *files_load(const char *path, uint32_t *size);

/* Whether there is anything with this path on the disk. */
bool files_exist(const char *path);

#endif
