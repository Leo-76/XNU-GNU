/* * et ? dans le dernier element du chemin */
#include "sh.h"
static int convient(const char *m, const char *s)
{
    if (!*m) return !*s;
    if (*m == '*') return convient(m + 1, s) || (*s && convient(m, s + 1));
    return *s && (*m == '?' || *m == *s) && convient(m + 1, s + 1);
}
int jokers(char *motif, char **sortie, int max)
{
    char *b = strrchr(motif, '/'), dossier[PATH_MAX] = ".", prefixe[PATH_MAX] = "";
    if (b) { snprintf(prefixe, b - motif + 2, "%s", motif); snprintf(dossier, sizeof dossier, "%s", prefixe); }
    const char *m = b ? b + 1 : motif;
    int f = open(dossier, O_RDONLY), n = 0; struct dirent d;
    if (f < 0) return 0;
    while (n < max && getdents(f, &d, sizeof d) == sizeof d) {
        if ((d.d_name[0] == '.' && *m != '.') || !convient(m, d.d_name)) continue;
        size_t l = strlen(prefixe) + strlen(d.d_name) + 1;
        char *s = malloc(l); snprintf(s, l, "%s%s", prefixe, d.d_name);
        int i = n++;                                    /* insertion en ordre */
        while (i && strcmp(sortie[i - 1], s) > 0) sortie[i] = sortie[i - 1], i--;
        sortie[i] = s;
    }
    close(f);
    return n;
}
