#include "lib.h"

/* These are volatile so that GCC doesn't notice what we're up to. */
static void write_to(volatile uint32_t address)
{
    *(volatile uint32_t *)address = 0;
}

static uint32_t call_myself(volatile uint32_t depth)
{
    return depth == 0 ? 0 : call_myself(depth + 1) + depth;
}

int main(const char *arguments)
{
    if (strcmp(arguments, "null") == 0)
        write_to(0);
    else if (strcmp(arguments, "kernel") == 0)
        write_to(0x100000);
    else if (strcmp(arguments, "halt") == 0)
        __asm__ volatile("cli; hlt");
    else if (strcmp(arguments, "stack") == 0)
        return (int)call_myself(1);

    print("Pick a way to crash:\n"
          "  run crash null     Write through a null pointer\n"
          "  run crash kernel   Overwrite the kernel\n"
          "  run crash halt     Try to stop the computer\n"
          "  run crash stack    Call a function that never stops calling itself\n");
    return 0;
}
