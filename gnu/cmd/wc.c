#include "gnu.h"
int main(int ac, char **av)
{
    usage_gnu(ac, av, "wc [-l|--lines] [-w|--words] [-c|--bytes] [FICHIER]");
    int i = 1, choix = 0;
    for (; i < ac && av[i][0] == '-' && av[i][1]; i++) {
        if (!strcmp(av[i], "-l") || !strcmp(av[i], "--lines")) choix |= 1;
        else if (!strcmp(av[i], "-w") || !strcmp(av[i], "--words")) choix |= 2;
        else if (!strcmp(av[i], "-c") || !strcmp(av[i], "--bytes")) choix |= 4;
        else return option_inconnue("wc", av[i]);
    }
    int f = i < ac ? open(av[i], O_RDONLY) : 0; if (f < 0) { erreur("wc", av[i]); return 1; }
    char b[512]; long n, v[3] = { 0 }; int dans = 0;
    while ((n = read(f, b, sizeof b)) > 0) for (long k = 0; k < n; k++, v[2]++) {
        v[0] += b[k] == '\n';
        if (b[k] == ' ' || b[k] == '\n' || b[k] == '\t') dans = 0; else if (!dans) dans = 1, v[1]++;
    }
    if (!choix) choix = 7;
    for (int k = 0, deja = 0; k < 3; k++) if (choix & (1 << k)) printf(deja++ ? " %ld" : "%ld", v[k]);
    if (i < ac) printf(" %s", av[i]);
    printf("\n");
    return 0;
}
