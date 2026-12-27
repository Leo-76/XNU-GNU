#include "libc.h"
int main(int ac, char **av)
{
    int s = SIGTERM, i = 1, r = 0;
    if (ac > 2 && av[1][0] == '-') s = atoi(av[1] + 1), i = 2;
    if (i >= ac) { dprintf(2, "usage: kill [-signal] pid...\n"); return 2; }
    for (; i < ac; i++) if (kill(atoi(av[i]), s)) erreur("kill", av[i]), r = 1;
    return r;
}
