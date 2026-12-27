/* init (pid 1) : ouvre la console et relance le shell */
#include "libc.h"
int main(void)
{
    open("/dev/console", O_RDWR); dup2(0, 1); dup2(0, 2);
    int f = open("/etc/motd", O_RDONLY); char t[256]; long n;
    if (f >= 0) { n = read(f, t, sizeof t); if (n > 0) write(1, t, n); close(f); }
    /* entree « UNIX V6 » ou « UNIX V7 » du menu : son shell d'abord, sous l'emulateur PDP-11 */
    const char *v = getenv("UNIX");
    if (v) {
        printf("UNIX V%s sous l'emulateur PDP-11. Commandes du projet : xecho xcat xuname xwc (style XNU),\ngecho gcat guname gwc (style GNU). Ctrl-D revient au shell du noyau.\n", v);
        int e = fork();
        if (!e) {
            setsid(); int g = getpgrp(); ioctl(0, TIOCSPGRP, &g);
            char *av6[] = { "pdp11", "-6", "/v6", "/bin/sh", NULL }, *av7[] = { "pdp11", "/v7", "/bin/sh", NULL };
            execvp("pdp11", *v == '6' ? av6 : av7); erreur("init", "pdp11"); _exit(127);
        }
        int p; while ((p = wait4(-1, NULL, 0)) != e && p > 0) { }
        printf("\nRetour au shell du noyau.\n");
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
