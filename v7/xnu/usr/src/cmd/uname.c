#include "libc.h"
int main(int ac, char **av)
{
    struct utsname u; uname(&u);
    const char *v[] = { u.sysname, u.nodename, u.release, u.version, u.machine };
    int choix = 0;
    for (int i = 1; i < ac; i++) for (const char *p = av[i] + 1; av[i][0] == '-' && *p; p++) {
        const char *o = strchr("snrvm", *p);
        if (*p == 'a') choix = 31; else if (o) choix |= 1 << (o - "snrvm");
        else { dprintf(2, "usage: uname [-amnrsv]\n"); return 1; }
    }
    if (!choix) choix = 1;
    for (int k = 0, deja = 0; k < 5; k++) if (choix & (1 << k)) printf(deja++ ? " %s" : "%s", v[k]);
    printf("\n");
    return 0;
}
