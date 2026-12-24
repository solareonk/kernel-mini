#include "lib.h"

#define HIGHEST 100

/* Returns 0 if this isn't a number we can use. */
static int parse(const char *text)
{
    int number = 0;

    if (!*text)
        return 0;
    for (; *text; text++) {
        if (*text < '0' || *text > '9')
            return 0;
        number = number * 10 + (*text - '0');
        if (number > HIGHEST)
            return 0;
    }
    return number;
}

int main(const char *arguments)
{
    (void)arguments;

    /* Nobody types at exactly the same moment twice, so this will do. */
    int secret = (int)(uptime() / 10 % HIGHEST) + 1;

    print("I'm thinking of a number from 1 to 100.\n");

    for (int tries = 1;; tries++) {
        char line[16];

        print("Your guess: ");
        read_line(line, sizeof(line));

        int guess = parse(line);

        if (guess == 0) {
            print("That's not a number from 1 to 100.\n");
        } else if (guess < secret) {
            print("Too low.\n");
        } else if (guess > secret) {
            print("Too high.\n");
        } else {
            print("That's it! You needed ");
            print_number(tries);
            print(tries == 1 ? " guess.\n" : " guesses.\n");
            return 0;
        }
    }
}
