/* place le noyau choisi a son adresse et lui passe la main, facon Multiboot */
#include "chargeur.h"
void sauter(u32 entree, const u32 *info) __attribute__((noreturn));
static void copie(void *d, const void *s, u32 n) { u8 *a = d; const u8 *b = s; while (n--) *a++ = *b++; }
static void ajoute(char *d, const char *s) { while (*d) d++; while ((*d++ = *s++)) { } }

void redemarrer(void)
{
    quitte_ecran();
    for (int i = 0; i < 100000 && (inb(0x64) & 2); i++) { }
    outb(0x64, 0xFE);
    for (volatile int i = 0; i < 10000000; i++) { }
    static const struct { u16 l; u32 a; } __attribute__((packed)) vide = { 0, 0 };
    __asm__ volatile("lidt %0; int3" :: "m"(vide));      /* sinon : triple faute */
    for (;;) { }
}
void lancer(const struct choix *c, const u32 *mbi)
{
    static u32 info[24];
    static char ligne[64];
    const u32 *modules = (const u32 *)mbi[6];             /* debut, fin, nom, reserve */
    const u32 *m = modules + 4 * c->noyau;                /* ordre de grub.cfg : xnu puis gnu */
    u8 *image = (u8 *)0x3000000;                          /* copie de travail a 48 Mo */
    copie(image, (const void *)m[0], m[1] - m[0]);
    info[0] = 1 | 4; info[1] = mbi[1]; info[2] = mbi[2];
    if (c->sans_echec) ajoute(ligne, "sansechec ");
    if (c->serie) ajoute(ligne, "serie ");
    if (c->qwerty) ajoute(ligne, "qwerty ");
    if (c->silence) ajoute(ligne, "silence ");
    if (c->unix_v) ajoute(ligne, c->unix_v == 6 ? "unix6 " : "unix7 ");
    info[4] = (u32)ligne;
    quitte_ecran();
    u32 entree = *(u32 *)(image + 24), phoff = *(u32 *)(image + 28);
    u16 taille = *(u16 *)(image + 42), nombre = *(u16 *)(image + 44);
    for (int i = 0; i < nombre; i++) {
        const u32 *p = (const u32 *)(image + phoff + i * taille);   /* type, off, vaddr, paddr, filesz, memsz */
        if (p[0] != 1) continue;
        copie((void *)p[3], image + p[1], p[4]);
        for (u32 k = p[4]; k < p[5]; k++) ((u8 *)p[3])[k] = 0;
    }
    while (inb(0x64) & 1) inb(0x60);                      /* vide le tampon clavier */
    sauter(entree, info);
}
