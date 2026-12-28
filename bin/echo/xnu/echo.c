/* echo a la BSD : seul -n est une option, les \ sont ecrits tels quels */
#include "libc.h"
int main(int ac, char **av)
{
    int i = 1, nl = 1;
    if (ac > 1 && !strcmp(av[1], "-n")) nl = 0, i = 2;
    for (int premier = i; i < ac; i++) { if (i > premier) write(1, " ", 1); write(1, av[i], strlen(av[i])); }
    if (nl) write(1, "\n", 1);
    return 0;
}
