#include "hote.h"
#include "pdp11.h"

u16 gestionnaire[17];                 /* 0 : defaut ; impair : ignore */
volatile int en_attente;              /* masque des signaux recus de l'hote */

/* ---------- signaux ---------- */
static void recu(int s) { en_attente |= 1 << s; }
int numero_hote(int s) { return s == V7_SIGINT ? SIGINT : s == V7_SIGQUIT ? SIGQUIT : s == 1 ? SIGHUP : s == 13 ? SIGPIPE : s == 14 ? SIGALRM : s == 15 ? SIGTERM : 0; }
void installe(int s, u16 g)
{
    int h = numero_hote(s);
    gestionnaire[s] = g;
    if (h) pose_signal(h, g & 1 ? SIG_IGN : g ? recu : SIG_DFL);
}
void empile_signal(int s)
{
    u16 g = gestionnaire[s];
    if (g & 1) return;
    if (!g) {
        if (s == V7_SIGSEGV) dprintf(2, "Memory fault (pc=%06o)\n", r[7]);
        if (s == V7_SIGILL) dprintf(2, "Illegal instruction (pc=%06o)\n", r[7]);
        _exit(128 + s);
    }
    u16 psw = N << 3 | Z << 2 | V << 1 | C;
    r[6] -= 2; ecrit_d(r[6], psw);
    r[6] -= 2; ecrit_d(r[6], r[7]);
    r[7] = g;
    if (s != V7_SIGILL && s != V7_SIGTRAP) installe(s, 0);
}

void signaux_recus(void)
{
    for (int h = 1; h < 32; h++) if (en_attente & (1 << h)) {
        en_attente &= ~(1 << h);
        for (int v = 1; v < 16; v++) if (numero_hote(v) == h) { empile_signal(v); break; }
    }
}
