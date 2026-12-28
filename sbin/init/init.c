/* init (pid 1) : ouvre la console et relance le shell */
#include "libc.h"
int main(void)
{
    open("/dev/console", O_RDWR); dup2(0, 1); dup2(0, 2);
    int f = open("/etc/motd", O_RDONLY); char t[256]; long n;
    if (f >= 0) { n = read(f, t, sizeof t); if (n > 0) write(1, t, n); close(f); }
    /* entree « GNU/XNU (emulateur PDP-11) » du menu : la machine d'abord */
    if (getenv("PDP11")) {
        int e = fork();
        if (!e) {
            setsid(); int g = getpgrp(); ioctl(0, TIOCSPGRP, &g);
            char *av[] = { "pdp11", "/pdp11/rk0", NULL };
            execvp("pdp11", av); erreur("init", "pdp11"); _exit(127);
        }
        int p; while ((p = wait4(-1, NULL, 0)) != e && p > 0) { }
        printf("Retour au shell du noyau.\n");
    }
    for (;;) {
        int sh = fork();
        if (!sh) {
            setsid(); int g = getpgrp(); ioctl(0, TIOCSPGRP, &g);
            char *av[] = { "sh", NULL };
            execvp("sh", av); erreur("init", "sh"); _exit(127);
        }
        int p; while ((p = wait4(-1, NULL, 0)) != sh && p > 0) { }
        dprintf(2, "[init] shell termine, relance\n");
    }
}
