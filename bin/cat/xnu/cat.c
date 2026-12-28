#include "libc.h"
static int numeros, ligne = 1, debut = 1;
static int copie(int f)
{
    char b[512]; long n;
    while ((n = read(f, b, sizeof b)) > 0) {
        if (!numeros) { write(1, b, n); continue; }
        for (long i = 0; i < n; i++) { if (debut) printf("%6d\t", ligne++); write(1, b + i, 1); debut = b[i] == '\n'; }
    }
    return n < 0;
}
int main(int ac, char **av)
{
    int i = 1, r = 0;
    for (; i < ac && av[i][0] == '-' && av[i][1]; i++) {
        if (strcmp(av[i], "-n")) { dprintf(2, "cat: illegal option -- %c\nusage: cat [-n] [file ...]\n", av[i][1]); return 1; }
        numeros = 1;
    }
    if (i == ac) return copie(0);
    for (; i < ac; i++) { int f = open(av[i], O_RDONLY); if (f < 0) { erreur("cat", av[i]); r = 1; continue; } r |= copie(f); close(f); }
    return r;
}
