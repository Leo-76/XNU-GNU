#ifndef PDP11_H
#define PDP11_H
#include <setjmp.h>
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;

enum { V7_SIGINT = 2, V7_SIGQUIT = 3, V7_SIGILL = 4, V7_SIGTRAP = 5, V7_SIGIOT = 6, V7_SIGEMT = 7,
       V7_SIGBUS = 10, V7_SIGSEGV = 11 };

extern u16 r[8], pc_instruction;
extern int v6;                              /* 1 : appels et formats d'UNIX V6 */
extern int N, Z, V, C, separes;
extern u8 mem_i[65536], mem_d[65536];
extern u32 brk_haut, pile_bas;
extern jmp_buf faute;

void cpu_pas(void);
u16 lit_d(u16 a);
void ecrit_d(u16 a, u16 v);
void appel_systeme(int num);
/* chemins.c */
void racine_est(const char *r);
void normalise(const char *p, char *d);
const char *chemin_hote(u16 a);                /* chemin du programme PDP-11 -> chemin reel */
void chemin_reel(const char *v, char *d, int max);
void change_dossier(const char *v);
int est_racine(const char *reel);
u16 numero_inode(unsigned long ino);          /* en V6, la racine porte le numero 1 */
/* dossier.c */
int ouvre_dossier(const char *p);
/* charge.c */
int charge(const char *chemin, int argc, char **argv, int envc, char **env);
/* signaux.c */
extern u16 gestionnaire[17];
extern volatile int en_attente;
void installe(int s, u16 g);
void empile_signal(int s);
int numero_hote(int s);
void signaux_recus(void);
/* v6.c */
void appel_v6(int num, const u16 *a);
/* appels.c */
void long_pdp(u16 a, u32 v);
extern u8 est_dossier[64];
#endif
