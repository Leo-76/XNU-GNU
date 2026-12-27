#include "libc.h"
int main(int ac, char **av)
{
    if (ac != 3) { dprintf(2, "usage: mv source destination\n"); return 2; }
    char chemin[PATH_MAX]; struct stat st;
    const char *d = av[2], *nom = strrchr(av[1], '/'); nom = nom ? nom + 1 : av[1];
    if (!stat(d, &st) && S_ISDIR(st.st_mode)) { snprintf(chemin, sizeof chemin, "%s/%s", d, nom); d = chemin; }
    if (rename(av[1], d)) { erreur("mv", av[1]); return 1; }
    return 0;
}
