/* Le chargeur de demarrage du projet : GRUB ne fait que le charger avec les deux noyaux en modules. */
#ifndef CHARGEUR_H
#define CHARGEUR_H
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
static inline void outb(u16 p, u8 v) { __asm__ volatile("outb %0,%1" :: "a"(v), "Nd"(p)); }
static inline u8 inb(u16 p) { u8 v; __asm__ volatile("inb %1,%0" : "=a"(v) : "Nd"(p)); return v; }

/* ecran.c : on compose une image, puis on l'affiche (VGA et port serie) */
void ecran_init(void); void efface(void); void texte(int x, int y, const char *s, u8 attr);
void barre(int x, int y, int n, u8 attr); void cadre(int x, int y, int l, int h); void trait(int x, int y, int l);
void affiche(void); void quitte_ecran(void);
/* touches.c */
enum { RIEN, HAUT = 256, BAS, ENTREE, ESPACE, ECHAP };
int touche(void); int seconde(void);
/* menu.c : ce que l'utilisateur a choisi */
enum { NOYAU_XNU, NOYAU_GNU };
struct choix { int noyau, sans_echec, serie, qwerty, silence, emulateur; };
void menu(struct choix *c);
/* lancer.c */
void lancer(const struct choix *c, const u32 *mbi) __attribute__((noreturn));
void redemarrer(void) __attribute__((noreturn));
int serie_presente(void);
#endif
