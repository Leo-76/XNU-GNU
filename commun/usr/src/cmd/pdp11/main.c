/* pdp11 [-6] [-t] racine programme [arguments] : execute un programme de V7 (ou de V6 avec -6) */
#include "hote.h"
#include "pdp11.h"
int v6;
extern int trace;

int main(int argc, char **argv)
{
    int i = 1;
    for (; i < argc && argv[i][0] == '-'; i++) {
        if (!strcmp(argv[i], "-6")) v6 = 1;
        else if (!strcmp(argv[i], "-t")) trace = 1;
    }
    if (argc - i < 2) { dprintf(2, "usage: pdp11 [-6] [-t] racine programme [arguments]\n"); return 2; }
    racine_est(argv[i]);
    i++;
    char *env[] = { "PATH=:/bin:/usr/bin", "HOME=/", "TERM=vt100" };
    char chemin[1600], n[1024];
    chemin_reel(argv[i], chemin, sizeof chemin);
    normalise(argv[i], n);
    int e = charge(chemin, argc - i, argv + i, 3, env);
    if (e) { dprintf(2, "pdp11: %s: erreur %d\n", n, e); return 126; }
    for (;;) {
        u16 avant[8];
        memcpy(avant, r, sizeof r);
        int s = setjmp(faute);
        if (s) {                     /* faute : on defait l'instruction pour pouvoir la rejouer */
            memcpy(r, avant, sizeof r);
            if (gestionnaire[s] & 1) _exit(128 + s);
            empile_signal(s);
            continue;
        }
        cpu_pas();
        if (en_attente) signaux_recus();
    }
}
