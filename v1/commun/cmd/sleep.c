#include "libc.h"
int main(int ac, char **av)
{
    if (ac != 2) { dprintf(2, "usage: sleep secondes\n"); return 2; }
    struct timespec t = { atoi(av[1]), 0 };
    return nanosleep(&t) ? 1 : 0;
}
