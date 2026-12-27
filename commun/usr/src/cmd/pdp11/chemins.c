#include "hote.h"
#include "pdp11.h"

static char racine[512], ici[1024] = "/";
void racine_est(const char *r) { snprintf(racine, sizeof racine, "%s", r); }

/* ---------- chemins : le programme ne voit que le dossier « racine » ---------- */
void normalise(const char *p, char *d)
{
    char tmp[2048], *mot, *s;
    snprintf(tmp, sizeof tmp, "%s/%s", *p == '/' ? "" : ici, p);
    strcpy(d, "");
    for (s = tmp; (mot = strsep(&s, "/"));) {
        if (!*mot || !strcmp(mot, ".")) continue;
        if (!strcmp(mot, "..")) { char *f = strrchr(d, '/'); if (f) *f = 0; continue; }
        if (strlen(d) + strlen(mot) + 2 < 1024) { strcat(d, "/"); strcat(d, mot); }
    }
    if (!*d) strcpy(d, "/");
}
const char *chemin_hote(u16 a)
{
    static char tampons[2][1600];
    static int k;
    char v7[512], n[1024];
    int i = 0;
    while (i < 511 && mem_d[(u16)(a + i)]) { v7[i] = mem_d[(u16)(a + i)]; i++; }
    v7[i] = 0;
    char *d = tampons[k ^= 1];
    if (!*v7) { strcpy(d, ""); return d; }
    normalise(v7, n);
    if (!strcmp(n, "/dev/null") || !strcmp(n, "/dev/tty")) strcpy(d, n);
    else snprintf(d, sizeof tampons[0], "%s%s", racine, n);
    return d;
}

void chemin_reel(const char *v, char *d, int max)
{
    char n[1024];
    normalise(v, n);
    snprintf(d, max, "%s%s", racine, n);
}
void change_dossier(const char *v) { char n[1024]; normalise(v, n); strcpy(ici, n); }
int est_racine(const char *p)
{
    size_t n = strlen(racine);
    if (strncmp(p, racine, n)) return 0;
    for (p += n; *p == '/' || *p == '.'; p++) { }
    return !*p;
}
u16 numero_inode(unsigned long ino)
{
    struct stat s;
    if (v6 && !stat(racine, &s) && ino == (unsigned long)s.st_ino) return 1;
    u16 n = (u16)ino;
    return n ? n : 1;
}
