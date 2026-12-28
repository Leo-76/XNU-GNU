/* essais de la convention « facon GNU/Linux » */
#include "libc.h"
static int bons, total;
static void v(const char *nom, int ok) { total++; bons += ok; printf("%s %s\n", ok ? "OK   " : "ECHEC", nom); }
int main(void)
{
    int fd[2], st = 0; char c = 0;
    v("getpid = appel 39", __appel(39, 0, 0, 0, 0, 0) == getpid());
    v("erreur negative dans rax (-EBADF)", __appel(3, 99, 0, 0, 0, 0) == -EBADF);
    v("appel inconnu = -ENOSYS", __appel(9999, 0, 0, 0, 0, 0) == -ENOSYS);
    v("pipe : tableau ecrit en memoire", !pipe(fd) && fd[0] != fd[1]);
    int p = fork();
    if (!p) { write(fd[1], "x", 1); _exit(7); }
    v("fork : 0 chez l'enfant", p > 0 && read(fd[0], &c, 1) == 1 && c == 'x');
    v("wait4 : statut de l'enfant", wait4(p, &st, 0) == p && WEXITSTATUS(st) == 7);
    printf("ABI GNU : %d/%d\n", bons, total);
    return bons != total;
}
