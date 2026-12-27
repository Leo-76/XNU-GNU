#include "libc.h"
int main(int ac, char **av)
{
    int r = 0, force = ac > 1 && !strcmp(av[1], "-f");
    for (int i = 1 + force; i < ac; i++) if (unlink(av[i]) && !(force && errno == ENOENT)) erreur("rm", av[i]), r = 1;
    return r;
}
