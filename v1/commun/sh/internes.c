/* commandes internes : elles changent le shell lui-meme */
#include "sh.h"
int interne(int ac, char **av)
{
    const char *c = av[0];
    if (!strcmp(c, "cd")) {
        const char *d = ac > 1 ? av[1] : getenv("HOME");
        if (chdir(d ? d : "/")) { erreur("cd", d); return 1; }
        return 0;
    }
    if (!strcmp(c, "exit")) exit(ac > 1 ? atoi(av[1]) : statut);
    if (!strcmp(c, "export")) {
        for (int i = 1; i < ac; i++) { char *e = strchr(av[i], '='); if (e) { *e = 0; setenv(av[i], e + 1); *e = '='; } }
        if (ac == 1) for (int i = 0; environ[i]; i++) puts_(environ[i]);
        return 0;
    }
    if (!strcmp(c, "unset")) { for (int i = 1; i < ac; i++) unsetenv(av[i]); return 0; }
    if (ac == 1 && strchr(c, '=') && c[0] != '=') { char *e = strchr(c, '='); *e = 0; setenv(c, e + 1); return 0; }
    return -1;                                          /* pas une commande interne */
}
