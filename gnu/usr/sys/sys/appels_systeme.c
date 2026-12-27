/* ABI « facon Linux » : le numero est directement celui de la table, l'erreur
   reste -errno dans rax : il n'y a presque rien a faire. */
#include "k.h"

int  abi_entree(struct cadre *c) { (void)c; return 1; }
void abi_sortie(struct cadre *c) { (void)c; }
u64  abi_relance(u64 n) { return n; }
void abi_fils(struct cadre *c) { c->rax = 0; }
int abi_tube_valide(u64 adresse) { return user_ok(adresse, 8, 1); }
long abi_tube(struct cadre *c, u64 adresse, int lit, int ecrit)
{
    (void)c;                      /* les deux descripteurs vont en memoire */
    ((i32 *)adresse)[0] = lit;
    ((i32 *)adresse)[1] = ecrit;
    return 0;
}
