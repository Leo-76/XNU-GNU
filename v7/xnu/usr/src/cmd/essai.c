/* essais de la convention « facon XNU » */
#include "libc.h"
static int bons, total;
static void v(const char *nom, int ok) { total++; bons += ok; printf("%s %s\n", ok ? "OK   " : "ECHEC", nom); }
int main(void)
{
    long s; int cf, fd[2], st = 0; char c = 0;
    long r = __xnu(CODE(CLASSE_BSD, 20), 0, 0, 0, 0, 0, &s, &cf);
    v("getpid = classe BSD, appel 20", !cf && r == getpid());
    r = __xnu(CODE(CLASSE_BSD, 6), 99, 0, 0, 0, 0, &s, &cf);
    v("erreur : retenue levee, EBADF positif", cf && r == 9);
    r = __xnu(CODE(CLASSE_BSD, 9999), 0, 0, 0, 0, 0, &s, &cf);
    v("appel inconnu : ENOSYS BSD (78)", cf && r == 78);
    v("pipe : descripteurs dans rax et rdx", !pipe(fd) && fd[0] != fd[1]);
    int p = fork();
    if (!p) { write(fd[1], "x", 1); _exit(7); }
    v("fork : rdx = 1 chez l'enfant", p > 0 && read(fd[0], &c, 1) == 1 && c == 'x');
    v("wait4 : statut de l'enfant", wait4(p, &st, 0) == p && WEXITSTATUS(st) == 7);
    printf("ABI XNU : %d/%d\n", bons, total);
    return bons != total;
}
