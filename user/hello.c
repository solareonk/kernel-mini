#include "lib.h"

int main(const char *arguments)
{
    print("Hello, ");
    print(*arguments ? arguments : "world");
    print("!\nI'm a program from the disk, running in user mode.\n");
    return 0;
}
