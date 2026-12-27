/* la partie qui depend du systeme porteur */
#include "hote.h"
#ifdef SUR_HOTE
void pose_signal(int sig, gere h) { struct sigaction a; memset(&a, 0, sizeof a); a.sa_handler = h; sigaction(sig, &a, NULL); }
int attend(int *s) { return wait(s); }
int fichier_temporaire(void) { FILE *t = tmpfile(); if (!t) return -1; int f = dup(fileno(t)); fclose(t); return f; }
int parcourt_dossier(const char *p, void (*f)(unsigned long, const char *))
{
    DIR *d = opendir(p); struct dirent *e;
    if (!d) return -1;
    while ((e = readdir(d))) f(e->d_ino, e->d_name);
    closedir(d);
    return 0;
}
unsigned maintenant(void) { return (unsigned)time(NULL); }
#else
void __retour_signal(void);
void pose_signal(int sig, gere h)
{
    struct sigaction a; memset(&a, 0, sizeof a);       /* pas de SA_RESTART : read() doit etre interrompu */
    a.sa_handler = h; a.sa_flags = SA_RESTORER; a.sa_restorer = __retour_signal;
    __appel(SYS_sigaction, sig, (long)&a, 0, 0, 0);
}
int attend(int *s) { return wait4(-1, s, 0); }
int fichier_temporaire(void)
{
    char nom[32]; static int n;
    snprintf(nom, sizeof nom, "/tmp/.pdp%d-%d", getpid(), n++);
    int f = open(nom, O_RDWR | O_CREAT | O_TRUNC, 0600);
    if (f >= 0) unlink(nom);
    return f;
}
int parcourt_dossier(const char *p, void (*f)(unsigned long, const char *))
{
    int d = open(p, O_RDONLY); struct dirent e;
    if (d < 0) return -1;
    while (getdents(d, &e, sizeof e) == sizeof e) f(e.d_ino, e.d_name);
    close(d);
    return 0;
}
unsigned maintenant(void) { struct timeval t = { 0, 0 }; __appel(SYS_gettimeofday, (long)&t, 0, 0, 0, 0); return (unsigned)t.tv_sec; }
#endif
