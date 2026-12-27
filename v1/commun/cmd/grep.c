/* grep : cherche un texte simple (pas d'expression reguliere) */
#include "libc.h"
static int trouve;
static void filtre(int f, const char *motif)
{
    char l[2048]; int n = 0; char c;
    for (;;) {
        long r = read(f, &c, 1);
        if (r == 1 && c != '\n') { if (n < 2047) l[n++] = c; continue; }
        if (r != 1 && !n) return;
        l[n] = 0; n = 0;
        if (strstr(l, motif)) puts_(l), trouve = 1;
        if (r != 1) return;
    }
}
int main(int ac, char **av)
{
    if (ac < 2) { dprintf(2, "usage: grep texte [fichier...]\n"); return 2; }
    if (ac == 2) filtre(0, av[1]);
    for (int i = 2; i < ac; i++) { int f = open(av[i], O_RDONLY); if (f < 0) { erreur("grep", av[i]); continue; } filtre(f, av[1]); close(f); }
    return !trouve;
}
