/* wc a la BSD : colonnes de 8 caracteres */
#include "libc.h"
int main(int ac, char **av)
{
    int i = 1, choix = 0;
    for (; i < ac && av[i][0] == '-' && av[i][1]; i++) for (const char *p = av[i] + 1; *p; p++) {
        if (*p == 'l') choix |= 1; else if (*p == 'w') choix |= 2; else if (*p == 'c') choix |= 4;
        else { dprintf(2, "usage: wc [-clw] [file]\n"); return 1; }
    }
    int f = i < ac ? open(av[i], O_RDONLY) : 0; if (f < 0) { erreur("wc", av[i]); return 1; }
    char b[512]; long n, v[3] = { 0 }; int dans = 0;
    while ((n = read(f, b, sizeof b)) > 0) for (long k = 0; k < n; k++, v[2]++) {
        v[0] += b[k] == '\n';
        if (b[k] == ' ' || b[k] == '\n' || b[k] == '\t') dans = 0; else if (!dans) dans = 1, v[1]++;
    }
    if (!choix) choix = 7;
    for (int k = 0; k < 3; k++) if (choix & (1 << k)) printf("%8ld", v[k]);
    if (i < ac) printf(" %s", av[i]);
    printf("\n");
    return 0;
}
