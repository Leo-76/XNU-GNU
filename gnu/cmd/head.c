#include "gnu.h"
int main(int ac, char **av)
{
    usage_gnu(ac, av, "head [-n N|--lines=N] [FICHIER]");
    int i = 1, max = 10;
    for (; i < ac && av[i][0] == '-' && av[i][1]; i++) {
        if (!strcmp(av[i], "-n") && i + 1 < ac) max = atoi(av[++i]);
        else if (!strncmp(av[i], "--lines=", 8)) max = atoi(av[i] + 8);
        else return option_inconnue("head", av[i]);
    }
    int f = i < ac ? open(av[i], O_RDONLY) : 0; if (f < 0) { erreur("head", av[i]); return 1; }
    char c;
    while (max > 0 && read(f, &c, 1) == 1) { write(1, &c, 1); max -= c == '\n'; }
    return 0;
}
