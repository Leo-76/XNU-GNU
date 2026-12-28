#include "libc.h"
int main(int ac, char **av)
{
    int r = 0;
    if (ac < 2) { dprintf(2, "usage: mkdir dossier...\n"); return 2; }
    for (int i = 1; i < ac; i++) if (mkdir(av[i], 0777)) erreur("mkdir", av[i]), r = 1;
    return r;
}
