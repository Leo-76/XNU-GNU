/* le menu. Codes CP437 : \x82 e aigu, \x8a e grave, \x90 E aigu */
#include "chargeur.h"
#define N 8
static const char *const noyaux[2] = { "XNU hybride", "GNU hybride" };

static void ligne(int y, int choisi, const char *s)
{
    if (choisi) barre(16, y, 48, 0x70);
    texte(16, y, s, choisi ? 0x70 : 0x07);
}
static void dessine(const struct choix *c, int sel, int reste, int pause)
{
    static const char *const haut[6] = { "1. D\x82marrer la console", "2. Mode sans \x82" "chec (sans disque ni profil)",
                                         "3. Console s\x82rie", "4. UNIX V6/GNU/XNU (\x82mulateur PDP-11)",
                                         "5. UNIX V7/GNU/XNU (\x82mulateur PDP-11)", "6. Red\x82marrer" };
    efface(); cadre(13, 2, 55, 19); trait(14, 4, 53);
    texte(16, 3, "Chargeur de d\x82marrage XNU / GNU hybride : console", 0x07);
    for (int i = 0; i < 6; i++) {
        ligne(6 + i, sel == i, haut[i]);
        if (sel == i && i < 5) texte(57, 6 + i, "[Entr\x82" "e]", 0x70);
    }
    texte(16, 13, "Noyau : ", 0x07);
    if (sel == 6) barre(24, 13, 30, 0x70);
    texte(24, 13, "7. ", sel == 6 ? 0x70 : 0x07); texte(27, 13, noyaux[c->noyau], sel == 6 ? 0x70 : 0x07);
    texte(39, 13, c->noyau ? "(2 sur 2)" : "(1 sur 2)", sel == 6 ? 0x70 : 0x07);
    texte(16, 14, "Options : ", 0x07);
    if (sel == 7) barre(26, 14, 28, 0x70);
    texte(26, 14, "8. Options de d\x82marrage", sel == 7 ? 0x70 : 0x07);
    texte(16, 16, "Fl\x8a" "ches ou chiffre pour choisir,", 0x07);
    texte(16, 17, "[Entr\x82" "e] pour d\x82marrer.", 0x07);
    if (pause) texte(3, 22, "En pause. [Espace] pour continuer le compte, [Entr\x82" "e] pour d\x82marrer.", 0x07);
    else {
        char t[] = "D\x82marrage dans 00 s. [Espace] pour mettre en pause.";
        t[15] = reste >= 10 ? '0' + reste / 10 : ' '; t[16] = '0' + reste % 10;
        texte(14, 22, t, 0x07);
    }
    affiche();
}
static void options(struct choix *c)
{
    int sel = 0;
    for (;;) {
        efface(); cadre(13, 6, 55, 11); trait(14, 8, 53);
        texte(16, 7, "Options de d\x82marrage", 0x07);
        ligne(10, sel == 0, c->qwerty ? "1. Clavier : QWERTY" : "1. Clavier : AZERTY");
        ligne(11, sel == 1, c->silence ? "2. Messages du noyau : non" : "2. Messages du noyau : oui");
        ligne(12, sel == 2, "3. Retour");
        texte(16, 14, "[Entr\x82" "e] change, [\x90" "chap] revient.", 0x07);
        affiche();
        int t;
        while ((t = touche()) == RIEN) { }
        if (t == ECHAP) return;
        if (t == HAUT) sel = (sel + 2) % 3;
        if (t == BAS) sel = (sel + 1) % 3;
        if (t >= '1' && t <= '3') sel = t - '1';
        if (t == ENTREE || (t >= '1' && t <= '3')) {
            if (sel == 2) return;
            if (sel == 0) c->qwerty = !c->qwerty; else c->silence = !c->silence;
        }
    }
}
void menu(struct choix *c)
{
    int sel = 0, reste = 10, pause = 0, avant = seconde();
    dessine(c, sel, reste, pause);
    for (;;) {
        int t = touche(), la;
        if (t == RIEN) {
            if (pause || (la = seconde()) == avant) continue;
            avant = la;
            if (--reste <= 0) break;                                   /* sel vaut 0 : la console */
            dessine(c, sel, reste, pause);
            continue;
        }
        int valide = t == ENTREE;
        if (t == ESPACE) { pause = !pause; avant = seconde(); }
        else pause = 1;
        if (t == HAUT) sel = (sel + N - 1) % N;
        if (t == BAS) sel = (sel + 1) % N;
        if (t >= '1' && t < '1' + N) sel = t - '1', valide = sel >= 6;   /* 7 et 8 agissent tout de suite */
        if (valide) {
            if (sel == 5) redemarrer();
            if (sel == 6) c->noyau = !c->noyau;
            else if (sel == 7) options(c);
            else break;
            sel = 0;                        /* apres un choix, [Entree] demarre */
        }
        dessine(c, sel, reste, pause);
    }
    c->sans_echec = sel == 1;
    c->serie = sel == 2;
    c->unix_v = sel == 3 ? 6 : sel == 4 ? 7 : 0;
}
