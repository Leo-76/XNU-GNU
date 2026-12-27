#include "gnu.h"
int main(int ac, char **av)
{
    usage_gnu(ac, av, "uname [-a|--all] [-s] [-n] [-r] [-v] [-m] [-o]");
    struct utsname u; uname(&u);
    const char *v[] = { u.sysname, u.nodename, u.release, u.version, u.machine, "GNU-hybride" };
    int choix = 0;
    for (int i = 1; i < ac; i++) {
        if (!strcmp(av[i], "--all")) { choix = 63; continue; }
        if (av[i][0] != '-' || !av[i][1]) return option_inconnue("uname", av[i]);
        for (const char *p = av[i] + 1; *p; p++) {
            const char *o = strchr("snrvmo", *p);
            if (*p == 'a') choix = 63; else if (o) choix |= 1 << (o - "snrvmo"); else return option_inconnue("uname", av[i]);
        }
    }
    if (!choix) choix = 1;
    for (int k = 0, deja = 0; k < 6; k++) if (choix & (1 << k)) printf(deja++ ? " %s" : "%s", v[k]);
    printf("\n");
    return 0;
}
