#include "path.h"

#include "lib.h"
#include "text.h"

bool path_from_arguments(char *to, size_t size, const char *arguments)
{
    size_t length = 0;
    char   end    = '\0';

    while (*arguments == ' ')
        arguments++;
    if (*arguments == '"')
        end = *arguments++;

    while (*arguments && *arguments != end) {
        if (length + 1 == size)
            return false;
        to[length++] = *arguments++;
    }

    /* No name ends with a space, so that can only be a slip of the thumb. */
    while (length > 0 && to[length - 1] == ' ')
        length--;
    to[length] = '\0';
    return true;
}

const char *path_name(const char *path)
{
    const char *name = path;

    for (; *path; path++)
        if (*path == '/')
            name = path + 1;
    return name;
}

void path_go_up(char *path)
{
    size_t length = (size_t)(path_name(path) - path);

    path[length > 0 ? length - 1 : 0] = '\0';
}

bool path_add(char *path, size_t size, const char *name)
{
    return (!*path || append(path, size, "/")) && append(path, size, name);
}

/* The same rules as folder_allows in src/folder.c. */
bool path_allows(const char *name)
{
    const char *forbidden = "\"*/:<>?\\|";
    size_t      length    = strlen(name);

    if (length == 0 || length >= NAME_SIZE ||
        name[length - 1] == '.' || name[length - 1] == ' ')
        return false;

    for (; *name; name++) {
        if (*name < ' ' || *name > '~')
            return false;
        for (const char *c = forbidden; *c; c++)
            if (*name == *c)
                return false;
    }
    return true;
}
