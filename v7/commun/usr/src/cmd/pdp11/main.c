/* pdp11 disque.rk : demarre la machine sur ce disque */
#include "pdp11.h"

int main(int argc, char **argv) {
    if (argc < 2) { dprintf(2, "usage: %s disque.rk\n", argv[0]); return 1; }
    int f = open(argv[1], O_RDONLY);
    if (f < 0) { dprintf(2, "pdp11: %s: disque introuvable\n", argv[1]); return 1; }
    long taille = 0, n;
    while (taille < RK_MAX && (n = read(f, rk05 + taille, RK_MAX - taille)) > 0) taille += n;
    close(f);
#ifdef SUR_HOTE
    { extern const char *image_a_ecrire; extern long image_taille; if (getenv("PDP11_ECRIRE")) image_a_ecrire = argv[1], image_taille = taille; }
#endif
    if (taille < 512) return 1;
    memcpy(mem, rk05, 512);   /* amorce : secteur 0 en memoire a 0, comme la ROM de boot RK */
    R[6] = 02000; R[0] = 0; R[7] = 0; psw = 0340;
    static const char banniere[] =
        "\r\n  GNU/XNU sur PDP-11/45 emule : un vrai UNIX V6 demarre du disque rk0.\r\n"
        "  A l'invite @ tapez  rkunix  puis  login : root\r\n"
        "  Commandes du projet : xecho xcat xwc xuname (XNU), gecho gcat gwc guname (GNU)\r\n"
        "  # efface un caractere (comme en 1975) ; Ctrl-E quitte l'emulateur\r\n\r\n";
    write(1, banniere, sizeof banniere - 1);
    console_brute(1);
    long long last_tick = nanosecondes();
    unsigned long cnt = 0;
    for (;;) {
        int v = setjmp(jb); ifetch = 0;
        if (v) {
            int vec = v & 0xffff;
            if (v & 0x10000) memcpy(R, sv, sizeof R);        /* abort MMU / bus error : on restaure les registres */
            waiting = 0;
            takevec(vec);
        }
        while (!halted) {
            if ((++cnt & 0x3ff) == 0) {
                lit_clavier();
                long long now = nanosecondes();
                if (now - last_tick >= 16666667LL) { last_tick = now; lks |= 0x80; if (lks & 0x40) kw_pend = 1; }
            }
            if (rk_wait && (waiting ? (rk_wait = 0, 1) : --rk_wait == 0)) { rk_cs |= 0x80; rk_pend = !!(rk_cs & 0x40); }
            int vec, lvl = pending_level(&vec);
            if (lvl > (int)((psw >> 5) & 7)) {
                if (vec == 060) rx_pend = 0; else if (vec == 064) tx_pend = 0; else if (vec == 0220) rk_pend = 0; else kw_pend = 0;
                waiting = 0; takevec(vec); continue;
            }
            if (waiting) { attendre_un_peu(); cnt |= 0x3ff; continue; }
            memcpy(sv, R, sizeof R);
            if ((sr0 & 1) && !(sr0 & 0xe000)) sr2 = R[7];
            run_one();
        }
        dprintf(2, "\r\nHALT a %o\r\n", R[7]);
        quitter();
    }
    return 0;
}
