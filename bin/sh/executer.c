/* un element de liste : tubes et redirections */
#include "sh.h"
static int redirige(enum genre g, const char *nom)
{
    int f = g == ENTREE ? open(nom, O_RDONLY) : open(nom, O_WRONLY | O_CREAT | (g == AJOUT ? O_APPEND : O_TRUNC), 0644);
    if (f < 0) { erreur("sh", nom); return -1; }
    int cible = g == ENTREE ? 0 : g == ERREURS ? 2 : 1;
    if (f != cible) { dup2(f, cible); close(f); }
    return 0;
}
/* dans le fils : redirections puis programme */
static void lance(struct jeton *j, int n)
{
    char *av[NMOT]; int ac = 0;
    for (int i = 0; i < n; i++) {
        if (j[i].g == MOT) av[ac++] = j[i].s;
        else { if (i + 1 >= n || j[i + 1].g != MOT) { dprintf(2, "sh: nom manquant apres la redirection\n"); _exit(2); }
               if (redirige(j[i].g, j[i + 1].s)) _exit(1);
               i++; }
    }
    av[ac] = NULL;
    if (!ac) _exit(0);
    int r = interne(ac, av);
    if (r >= 0) _exit(r);
    execvp(av[0], av);
    if (errno == ENOENT) { dprintf(2, "sh: %s: commande introuvable\n", av[0]); _exit(127); }
    erreur("sh", av[0]); _exit(126);
}
static void tube(struct jeton *j, int n, int fond)
{
    /* commande interne seule : dans le shell lui-meme */
    int simple = 1;
    for (int i = 0; i < n; i++) simple &= j[i].g == MOT;
    if (simple && !fond) {
        char *av[NMOT]; for (int i = 0; i < n; i++) av[i] = j[i].s; av[n] = NULL;
        int r = interne(n, av);
        if (r >= 0) { statut = r; return; }
    }
    int entree = 0, groupe = 0, dernier = 0, debut = 0;
    for (int i = 0; i <= n; i++) {
        if (i < n && j[i].g != TUBE) continue;
        int fd[2] = { -1, -1 };
        if (i < n && pipe(fd)) { erreur("sh", "tube"); statut = 1; return; }
        int p = fork();
        if (p < 0) { erreur("sh", "fork"); statut = 1; return; }
        if (!p) {
            setpgid(0, groupe);
            if (!fond) { int g = getpgrp(); ioctl(0, TIOCSPGRP, &g); }
            signal_mode(SIGINT, fond ? SIG_IGN : SIG_DFL); signal_mode(SIGQUIT, fond ? SIG_IGN : SIG_DFL);
            signal_mode(SIGTSTP, SIG_IGN); signal_mode(SIGTTOU, SIG_DFL); signal_mode(SIGTTIN, SIG_DFL);
            if (entree) { dup2(entree, 0); close(entree); }
            if (i < n) { close(fd[0]); dup2(fd[1], 1); close(fd[1]); }
            lance(j + debut, i - debut);
        }
        if (!groupe) groupe = p;
        setpgid(p, groupe);
        if (entree) close(entree);
        if (i < n) close(fd[1]), entree = fd[0];
        dernier = p; debut = i + 1;
    }
    if (fond) { dprintf(2, "[%d]\n", dernier); statut = 0; return; }
    int st, p;
    ioctl(0, TIOCSPGRP, &groupe);
    while ((p = wait4(-groupe, &st, 0)) > 0)
        if (p == dernier) statut = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
    int moi = getpgrp(); ioctl(0, TIOCSPGRP, &moi);
}
void executer(struct jeton *j, int n, int fond)
{
    tube(j, n, fond);
}
