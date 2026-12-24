#ifndef PATH_H
#define PATH_H

#include <stdbool.h>
#include <stddef.h>

/* Names of files, and where they are: "notes/todo.txt" is todo.txt in notes. */

/* As long as a name can be, and the 0 after it. */
#define NAME_SIZE 256

/*
 * Gets the path from what was typed after a program's name. It can have quotes
 * around it, but a path with spaces works without them too. Returns false if
 * it's too long.
 */
bool path_from_arguments(char *to, size_t size, const char *arguments);

/* Returns the part after the last slash. */
const char *path_name(const char *path);

/* Takes off the last part. What's left is the folder that it's in. */
void path_go_up(char *path);

/* Adds a name to the path of a folder. Returns false if there's no room. */
bool path_add(char *path, size_t size, const char *name);

/* Whether a new file could have this name. */
bool path_allows(const char *name);

#endif
