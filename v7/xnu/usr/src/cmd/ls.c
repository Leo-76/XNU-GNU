/* ls a la BSD : -F marque les dossiers et les programmes, -l affiche « total » */
#include "libc.h"
#define N 512
static int tout, longue, marque;
static void ligne(const char *chemin, const char *nom)
{
    struct stat s;
    if (lstat(chemin, &s)) { erreur("ls", chemin); return; }
    const char *m = !marque ? "" : S_ISDIR(s.st_mode) ? "/" : (S_ISREG(s.st_mode) && (s.st_mode & 0111)) ? "*" : "";
    if (!longue) { printf("%s%s\n", nom, m); return; }
    char d[11] = "----------";
    d[0] = S_ISDIR(s.st_mode) ? 'd' : S_ISCHR(s.st_mode) ? 'c' : S_ISLNK(s.st_mode) ? 'l' : S_ISFIFO(s.st_mode) ? 'p' : '-';
    for (int i = 0; i < 9; i++) if (s.st_mode & (0400 >> i)) d[i + 1] = "rwx"[i % 3];
    printf("%s %3u %-6s %-6s %8ld %s%s\n", d, s.st_nlink, s.st_uid ? "invite" : "root", s.st_gid ? "invite" : "wheel", s.st_size, nom, m);
}
static int liste(const char *p)
{
    struct stat s; struct dirent d; static char *noms[N]; int n = 0;
    if (stat(p, &s)) { erreur("ls", p); return 1; }
    if (!S_ISDIR(s.st_mode)) { ligne(p, p); return 0; }
    int f = open(p, O_RDONLY); if (f < 0) { erreur("ls", p); return 1; }
    while (n < N && getdents(f, &d, sizeof d) == sizeof d) {
        if (d.d_name[0] == '.' && !tout) continue;
        char *m = strdup(d.d_name); int i = n++;
        while (i && strcmp(noms[i - 1], m) > 0) noms[i] = noms[i - 1], i--;
        noms[i] = m;
    }
    close(f);
    if (longue) printf("total %d\n", n);
    for (int i = 0; i < n; i++) { char c[PATH_MAX]; snprintf(c, sizeof c, "%s/%s", p, noms[i]); ligne(c, noms[i]); }
    return 0;
}
int main(int ac, char **av)
{
    int i = 1, r = 0;
    for (; i < ac && av[i][0] == '-' && av[i][1]; i++) for (const char *o = av[i] + 1; *o; o++) {
        if (*o == 'a') tout = 1; else if (*o == 'l') longue = 1; else if (*o == 'F') marque = 1;
        else if (*o != '1') { dprintf(2, "ls: illegal option -- %c\nusage: ls [-1aFl] [file ...]\n", *o); return 1; }
    }
    if (i == ac) return liste(".");
    for (; i < ac; i++) r |= liste(av[i]);
    return r;
}
