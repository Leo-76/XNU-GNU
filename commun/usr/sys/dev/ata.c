/* Disque IDE (ATA) maitre du premier canal, en mode programme (PIO), sans interruption */
#include "k.h"
#define DONNEES 0x1F0
#define NOMBRE  0x1F2
#define LBA0    0x1F3
#define CHOIX   0x1F6
#define ETAT    0x1F7
#define CONTROLE 0x3F6
#define OCCUPE 0x80
#define PRET_D 0x08
#define ERREUR 0x21            /* ERR ou defaut materiel */

static inline u16 inw(u16 p) { u16 v; __asm__ volatile("inw %1,%0" : "=a"(v) : "Nd"(p)); return v; }
static void delai(void) { for (int i = 0; i < 4; i++) inb(CONTROLE); }
/* attend la fin de l'occupation puis, si demande, des donnees ; 0 ou -EIO */
static int attend(int donnees)
{
    for (int i = 0; i < 4000000; i++) {
        u8 s = inb(ETAT);
        if (s & OCCUPE) continue;
        if (s & ERREUR) return -EIO;
        if (!donnees || (s & PRET_D)) return 0;
    }
    return -EIO;
}
static void adresse(u32 lba, int n, u8 commande)
{
    outb(CHOIX, 0xE0 | ((lba >> 24) & 15)); delai();
    outb(NOMBRE, n); outb(LBA0, lba); outb(LBA0 + 1, lba >> 8); outb(LBA0 + 2, lba >> 16);
    outb(ETAT, commande);
    delai();
}
/* nombre de secteurs du disque, 0 s'il n'y en a pas */
u32 ata_init(void)
{
    if (inb(ETAT) == 0xFF) return 0;               /* aucun controleur */
    outb(CONTROLE, 2);                             /* pas d'interruption */
    outb(CHOIX, 0xA0); delai();
    outb(NOMBRE, 0); outb(LBA0, 0); outb(LBA0 + 1, 0); outb(LBA0 + 2, 0);
    outb(ETAT, 0xEC);                              /* IDENTIFY */
    delai();
    if (!inb(ETAT)) return 0;
    if (attend(1) || inb(LBA0 + 1) || inb(LBA0 + 2)) return 0;    /* lecteur optique ou SATA */
    u16 id[256];
    for (int i = 0; i < 256; i++) id[i] = inw(DONNEES);
    return id[60] | (u32)id[61] << 16;
}
int ata_lit(u32 lba, void *d, int n)
{
    if (attend(0)) return -EIO;
    adresse(lba, n, 0x20);
    for (u16 *p = d; n--;) {
        if (attend(1)) return -EIO;
        for (int i = 0; i < 256; i++) *p++ = inw(DONNEES);
    }
    return 0;
}
int ata_ecrit(u32 lba, const void *s, int n)
{
    if (attend(0)) return -EIO;
    adresse(lba, n, 0x30);
    for (const u16 *p = s; n--;) {
        if (attend(1)) return -EIO;
        for (int i = 0; i < 256; i++) outw(DONNEES, *p++);
    }
    return attend(0);
}
void ata_vide_cache(void) { if (!attend(0)) { outb(ETAT, 0xE7); delai(); attend(0); } }
