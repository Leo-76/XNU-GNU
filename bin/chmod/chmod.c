#include "libc.h"
int main(int ac, char **av)
{
    if (ac < 3) { dprintf(2, "usage: chmod mode-octal fichier...\n"); return 2; }
    int m = 0, r = 0;
    for (const char *p = av[1]; *p; p++) { if (*p < '0' || *p > '7') { dprintf(2, "chmod: mode octal attendu\n"); return 2; } m = m * 8 + *p - '0'; }
    for (int i = 2; i < ac; i++) if (chmod(av[i], m)) erreur("chmod", av[i]), r = 1;
    return r;
}
