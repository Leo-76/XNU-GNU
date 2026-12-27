#include "libc.h"
int main(int ac, char **av)
{
    int i = 1, max = 10;
    if (ac > 2 && !strcmp(av[1], "-n")) max = atoi(av[2]), i = 3;
    else if (ac > 1 && av[1][0] == '-') { dprintf(2, "usage: head [-n lines] [file]\n"); return 1; }
    int f = i < ac ? open(av[i], O_RDONLY) : 0; if (f < 0) { erreur("head", av[i]); return 1; }
    char c;
    while (max > 0 && read(f, &c, 1) == 1) { write(1, &c, 1); max -= c == '\n'; }
    return 0;
}
