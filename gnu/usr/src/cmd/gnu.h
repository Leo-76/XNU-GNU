/* ce que les commandes « au style GNU » ont en commun : --help et --version */
#include "libc.h"
static inline void usage_gnu(int ac, char **av, const char *aide)
{
    for (int i = 1; i < ac && strcmp(av[i], "--"); i++) {
        if (!strcmp(av[i], "--help")) { printf("Usage: %s\n", aide); exit(0); }
        if (!strcmp(av[i], "--version")) { printf("commande du cote GNU-hybride 1.0 (ce n'est pas un outil GNU)\n"); exit(0); }
    }
}
static inline int option_inconnue(const char *qui, const char *o)
{
    dprintf(2, "%s: option inconnue '%s'\nEssayez '%s --help'.\n", qui, o, qui);
    return 2;
}
