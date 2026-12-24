#include "lib.h"

static int is_prime(uint32_t n)
{
    for (uint32_t divisor = 2; divisor <= n / divisor; divisor++)
        if (n % divisor == 0)
            return 0;
    return n >= 2;
}

/*
 * Looks for prime numbers, and shows one now and then. It never sleeps, so
 * everything else only runs because the kernel steps in.
 */
int main(const char *arguments)
{
    (void)arguments;

    uint32_t shown_at = uptime();

    for (uint32_t n = 2;; n++) {
        if (!is_prime(n) || uptime() - shown_at < 100)
            continue;

        print_number((int)n);
        print("\n");
        shown_at = uptime();
    }
}
