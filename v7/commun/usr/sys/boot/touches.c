/* clavier PS/2 et port serie lus par scrutation ; l'horloge CMOS sert au compte a rebours */
#include "chargeur.h"
#define COM 0x3F8
static u8 cmos(u8 r) { outb(0x70, r); return inb(0x71); }
int seconde(void) { while (cmos(10) & 0x80) { } return cmos(0); }
static void patiente(void) { for (volatile int i = 0; i < 200000; i++) { } }
int touche(void)
{
    if (inb(0x64) & 1) {
        u8 s = inb(0x60);
        if (s == 0xE0 || (s & 0x80)) return RIEN;
        if (s == 0x48) return HAUT;
        if (s == 0x50) return BAS;
        if (s == 0x1C) return ENTREE;
        if (s == 0x39) return ESPACE;
        if (s == 0x01) return ECHAP;
        if (s >= 0x02 && s <= 0x0A) return '1' + s - 2;          /* rangee du haut, AZERTY comme QWERTY */
        if (s >= 0x4F && s <= 0x51) return '1' + s - 0x4F;       /* pave numerique 1 a 3 */
        if (s >= 0x4B && s <= 0x4D) return '4' + s - 0x4B;       /* 4 a 6 */
        return RIEN;
    }
    if (serie_presente() && (inb(COM + 5) & 1)) {
        u8 c = inb(COM);
        if (c == 27) {                                            /* fleche : ESC [ A, sinon Echap */
            for (int i = 0; i < 200 && !(inb(COM + 5) & 1); i++) patiente();
            if (!(inb(COM + 5) & 1)) return ECHAP;
            inb(COM);
            for (int i = 0; i < 200 && !(inb(COM + 5) & 1); i++) patiente();
            c = inb(COM);
            return c == 'A' ? HAUT : c == 'B' ? BAS : RIEN;
        }
        if (c == '\r' || c == '\n') return ENTREE;
        if (c == ' ') return ESPACE;
        if (c >= '1' && c <= '9') return c;
    }
    return RIEN;
}
