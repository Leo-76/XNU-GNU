#include "libc.h"
int main(int ac, char **av)
{
    int r = 0;
    for (int i = 1; i < ac; i++) if (rmdir(av[i])) erreur("rmdir", av[i]), r = 1;
    return r;
}
