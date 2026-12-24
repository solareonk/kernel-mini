#include "lib.h"

/* Never ends by itself. */
int main(const char *arguments)
{
    (void)arguments;

    for (int number = 1;; number++) {
        print_number(number);
        print("\n");
        sleep(1000);
    }
}
