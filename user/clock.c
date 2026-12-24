#include "lib.h"

/* Shows how long the kernel has been running, until somebody stops it. */
int main(const char *arguments)
{
    (void)arguments;

    for (;;) {
        uint32_t now     = uptime();
        int      seconds = (int)(now / 1000);

        print_number(seconds / 3600);
        print("h ");
        print_number(seconds / 60 % 60);
        print("m ");
        print_number(seconds % 60);
        print("s\n");

        /* Until the next second begins. */
        sleep(1000 - now % 1000);
    }
}
