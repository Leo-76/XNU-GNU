#include "libc.h"
int main(int ac, char **av)
{
    if (ac != 3) { dprintf(2, "usage: ln source lien\n"); return 2; }
    if (link(av[1], av[2])) { erreur("ln", av[2]); return 1; }
    return 0;
}
