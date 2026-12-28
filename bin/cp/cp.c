#include "libc.h"
int main(int ac, char **av)
{
    if (ac != 3) { dprintf(2, "usage: cp source destination\n"); return 2; }
    int e = open(av[1], O_RDONLY); if (e < 0) { erreur("cp", av[1]); return 1; }
    char chemin[PATH_MAX], b[4096]; struct stat st; long n;
    const char *d = av[2], *nom = strrchr(av[1], '/'); nom = nom ? nom + 1 : av[1];
    if (!stat(d, &st) && S_ISDIR(st.st_mode)) { snprintf(chemin, sizeof chemin, "%s/%s", d, nom); d = chemin; }
    struct stat a, z; if (!stat(av[1], &a) && !stat(d, &z) && a.st_ino == z.st_ino) { dprintf(2, "cp: source et destination identiques\n"); return 1; }
    int s = open(d, O_WRONLY | O_CREAT | O_TRUNC, 0644); if (s < 0) { erreur("cp", d); return 1; }
    while ((n = read(e, b, sizeof b)) > 0) if (write(s, b, n) != n) { erreur("cp", d); return 1; }
    if (n < 0) { erreur("cp", av[1]); return 1; }
    return 0;
}
