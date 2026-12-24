#include "lib.h"

/* Room for a line that is as long as the kernel allows, and the end of it. */
#define LINE_SIZE 128

static char text[16 * 1024];

/* Returns how long it is, or -1 if it's too big. */
static int load(const char *path)
{
    int size = read_file(path, text, sizeof(text) - LINE_SIZE);

    if (size < 0)
        return 0;
    if (size > (int)sizeof(text) - LINE_SIZE)
        return -1;

    /* Don't add to the last line if somebody forgot to end it. */
    if (size > 0 && text[size - 1] != '\n')
        text[size++] = '\n';
    return size;
}

/* Returns how long the text is with the new lines. */
static int add_lines(int size)
{
    while (size <= (int)sizeof(text) - LINE_SIZE) {
        size_t length = read_line(text + size, LINE_SIZE);

        if (length == 0)
            return size;
        size += (int)length;
        text[size++] = '\n';
    }
    print("That's all there is room for.\n");
    return size;
}

int main(const char *arguments)
{
    if (!*arguments) {
        print("Which file? Try: run note todo.txt\n");
        return 0;
    }

    int size = load(arguments);

    if (size < 0) {
        print(arguments);
        print(" is too big for this program.\n");
        return 1;
    }
    print(text);
    print("Type your lines, and an empty one to save.\n");
    size = add_lines(size);

    if (write_file(arguments, text, (size_t)size) != 0) {
        print(arguments);
        print(" can't be saved.\n");
        return 1;
    }
    print("Saved ");
    print(arguments);
    print(".\n");
    return 0;
}
