/* image 80x25 en memoire, envoyee au VGA texte et, en UTF-8 + ANSI, au port serie */
#include "chargeur.h"
#define COM 0x3F8
static u16 image[80 * 25];
static int serie;
int serie_presente(void) { return serie; }
static void envoie(u8 c)
{
    for (int i = 0; i < 100000 && !(inb(COM + 5) & 0x20); i++) { }
    outb(COM, c);
}
static void envoie_s(const char *s) { while (*s) envoie((u8)*s++); }
void ecran_init(void)
{
    outb(COM + 1, 0); outb(COM + 3, 0x80); outb(COM, 1); outb(COM + 1, 0);
    outb(COM + 3, 3); outb(COM + 2, 0xC7); outb(COM + 4, 0x0B);
    serie = inb(COM + 5) != 0xFF;
    outb(0x3D4, 0x0A); outb(0x3D5, 0x20);               /* cache le curseur */
}
void efface(void) { for (int i = 0; i < 80 * 25; i++) image[i] = 0x0720; }
void texte(int x, int y, const char *s, u8 a) { while (*s && x < 80) image[y * 80 + x++] = (u16)(a << 8 | (u8)*s++); }
void barre(int x, int y, int n, u8 a) { while (n--) image[y * 80 + x++] = (u16)(a << 8 | ' '); }
void trait(int x, int y, int l) { for (int i = 0; i < l; i++) image[y * 80 + x + i] = 0x07C4; }
void cadre(int x, int y, int l, int h)
{
    trait(x, y, l); trait(x, y + h - 1, l);
    for (int i = 1; i < h - 1; i++) image[(y + i) * 80 + x] = image[(y + i) * 80 + x + l - 1] = 0x07B3;
    image[y * 80 + x] = 0x07DA; image[y * 80 + x + l - 1] = 0x07BF;
    image[(y + h - 1) * 80 + x] = 0x07C0; image[(y + h - 1) * 80 + x + l - 1] = 0x07D9;
}
static const char *utf8(u8 c)
{
    switch (c) {
    case 0x82: return "é"; case 0x8A: return "è"; case 0x90: return "É"; case 0x85: return "à";
    case 0xC4: return "─"; case 0xB3: return "│"; case 0xDA: return "┌"; case 0xBF: return "┐"; case 0xC0: return "└"; case 0xD9: return "┘";
    }
    return "?";
}
void affiche(void)
{
    volatile u16 *vga = (volatile u16 *)0xB8000;
    for (int i = 0; i < 80 * 25; i++) vga[i] = image[i];
    if (!serie) return;
    envoie_s("\033[H\033[2J");
    for (int y = 0; y < 25; y++) {
        int fin = 80, inverse = 0;
        while (fin && image[y * 80 + fin - 1] == 0x0720) fin--;
        for (int x = 0; x < fin; x++) {
            u16 v = image[y * 80 + x]; u8 c = v & 255;
            if ((v >> 8 == 0x70) != inverse) inverse = !inverse, envoie_s(inverse ? "\033[7m" : "\033[0m");
            if (c < 128) envoie(c); else envoie_s(utf8(c));
        }
        envoie_s(inverse ? "\033[0m\r\n" : "\r\n");
    }
}
void quitte_ecran(void)
{
    efface(); affiche();
    if (serie) envoie_s("\033[H\033[2J");
    outb(0x3D4, 0x0A); outb(0x3D5, 0x0E);
}
