/* sh : le shell du projet (pas bash, aucun code tiers) */
#include "libc.h"
#define NMOT 128
#define TLIGNE 1024
enum genre { MOT, TUBE, ET, OU, SUITE, FOND, ENTREE, SORTIE, AJOUT, ERREURS };
struct jeton { enum genre g; char *s; };
extern int statut;
int lire_ligne(int fd, char *l, int max);                       /* lire.c */
int decouper(const char *l, struct jeton *j, int max);          /* decouper.c */
int jokers(char *motif, char **sortie, int max);                /* jokers.c */
void executer(struct jeton *j, int n, int fond);                         /* executer.c */
int interne(int ac, char **av);                                 /* internes.c */
void evaluer(const char *ligne);                                /* principal.c */
