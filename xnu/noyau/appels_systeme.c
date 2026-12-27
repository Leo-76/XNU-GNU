/* ABI « facon XNU » : la classe (bits 24 a 31) choisit Mach ou BSD ; les
   erreurs BSD sont positives, avec la retenue levee. */
#include "k.h"
#include "numeros.h"

long trap_mach(struct cadre *c, long n);

int abi_entree(struct cadre *c)
{
    long classe = c->rax >> 24, n = c->rax & 0xFFFFFF;
    if (classe == CLASSE_MACH) {                /* resultat direct, sans retenue */
        c->rax = trap_mach(c, n);
        return 0;
    }
    long interne = classe == CLASSE_BSD ? numero_interne(n) : classe == CLASSE_AUTRE ? n : -1;
    c->rax = interne < 0 ? 100000 : interne;    /* inconnu : ENOSYS */
    c->rflags &= ~1UL;
    return 1;
}
void abi_sortie(struct cadre *c)
{
    long r = c->rax;
    if (r < 0 && r > -4096) { c->rax = errno_bsd(-r); c->rflags |= 1; }
    else c->rflags &= ~1UL;
}
u64 abi_relance(u64 n) { return code_xnu(n); }
void abi_fils(struct cadre *c)
{
    c->rax = 0;
    c->rdx = 1;                                 /* « je suis l'enfant » */
    c->rflags &= ~1UL;
}
int abi_tube_valide(u64 adresse) { (void)adresse; return 1; }
long abi_tube(struct cadre *c, u64 adresse, int lit, int ecrit)
{
    (void)adresse;
    c->rdx = ecrit;                             /* les deux fd dans rax et rdx */
    return lit;
}
