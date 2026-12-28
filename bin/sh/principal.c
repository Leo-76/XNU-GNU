#include "sh.h"
int statut;
/* chaque element de la liste (; && || &) n'est decoupe qu'au moment de l'executer : $?, les
   variables et les jokers voient ainsi l'effet des commandes precedentes de la ligne */
void evaluer(const char *l)
{
    enum genre avant = SUITE;
    while (*l) {
        char element[TLIGNE], q = 0; int n = 0, long_op = 1; enum genre g = SUITE;
        for (; *l; l++) {
            if (q) { if (*l == q) q = 0; else if (q == '"' && *l == '\\' && l[1] && n < TLIGNE - 2) element[n++] = *l++; }
            else if (*l == '\'' || *l == '"') q = *l;
            else if (*l == '\\' && l[1] && n < TLIGNE - 2) element[n++] = *l++;
            else if (*l == '#' && (!n || element[n - 1] == ' ')) { l += strlen(l); break; }
            else if (*l == ';') break;
            else if (*l == '&') { if (l[1] == '&') g = ET, long_op = 2; else g = FOND; break; }
            else if (*l == '|' && l[1] == '|') { g = OU; long_op = 2; break; }
            if (n < TLIGNE - 1) element[n++] = *l;
        }
        element[n] = 0;
        if (*l) l += long_op; else g = SUITE;
        if ((avant == ET && statut) || (avant == OU && !statut)) { avant = g; continue; }
        struct jeton j[NMOT];
        int k = decouper(element, j, NMOT);
        if (k > 0) executer(j, k, g == FOND);
        else if (g == ET || g == OU) { dprintf(2, "sh: erreur de syntaxe\n"); statut = 2; return; }
        avant = g;
    }
}
static void invite(void)
{
    const char *p = getenv("PS1"); if (!p) p = "$ ";
    for (; *p; p++) {
        if (!strncmp(p, "$PWD", 4)) { char d[PATH_MAX]; if (getcwd(d, sizeof d)) dprintf(2, "%s", d); p += 3; }
        else write(2, p, 1);
    }
}
static void fichier(const char *nom)
{
    int f = open(nom, O_RDONLY); char l[TLIGNE];
    if (f < 0) return;
    while (lire_ligne(f, l, sizeof l) >= 0) evaluer(l);
    close(f);
}
int main(int ac, char **av)
{
    char l[TLIGNE];
    if (ac > 2 && !strcmp(av[1], "-c")) { evaluer(av[2]); return statut; }
    if (ac > 1) { fichier(av[1]); return statut; }
    signal_mode(SIGINT, SIG_IGN); signal_mode(SIGQUIT, SIG_IGN); signal_mode(SIGTSTP, SIG_IGN);
    signal_mode(SIGTTOU, SIG_IGN); signal_mode(SIGTTIN, SIG_IGN);
    if (!getenv("SANS_ECHEC")) fichier("/etc/profile");
    for (;;) {
        while (wait4(-1, NULL, WNOHANG) > 0) { }
        invite();
        if (lire_ligne(0, l, sizeof l) < 0) { dprintf(2, "exit\n"); return statut; }
        evaluer(l);
    }
}
