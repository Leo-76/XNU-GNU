/* Pages physiques et espaces d'adressage.
   Chaque processus a son PML4 et sa PDPT ; l'entree 0 (0-1 Go) designe le repertoire
   du noyau (supervision), l'entree 1 (1-2 Go) les pages du programme. */
#include "k.h"
extern u64 pd_noyau[], pml4_noyau[];
#define P 1UL
#define W 2UL
#define U 4UL
#define ADR(e) ((u64 *)((e) & 0x000ffffffffff000UL))

struct libre { struct libre *suiv; };
static struct libre *libres; static u64 n_libres, n_total;
/* une page peut etre projetee dans plusieurs espaces (memoire partagee) : on les compte */
static u16 refs[(1UL << 30) / PAGE];
#define PARTAGE (1UL << 9)      /* bit libre de l'entree : la page reste partagee apres fork */

void mm_init(u64 debut, u64 fin)
{
    debut = (debut + PAGE - 1) & ~(PAGE - 1);
    for (u64 a = fin & ~(PAGE - 1); a >= debut + PAGE; a -= PAGE) { refs[(a - PAGE) / PAGE] = 1; page_free((void *)(a - PAGE)); }
    n_total = n_libres;
}
void *page_alloc(void)
{
    struct libre *p = libres;
    if (!p) return NULL;
    libres = p->suiv; n_libres--;
    memset(p, 0, PAGE);
    refs[(u64)p / PAGE] = 1;
    return p;
}
void page_ref(void *v) { refs[(u64)v / PAGE]++; }
void page_free(void *v) { struct libre *p = v; if (--refs[(u64)v / PAGE]) return; p->suiv = libres; libres = p; n_libres++; }
u64 pages_libres(void) { return n_libres; }
u64 pages_totales(void) { return n_total; }

u64 *vm_nouveau(void)
{
    u64 *pml4 = page_alloc(), *pdpt = page_alloc(), *pd = page_alloc();
    if (!pml4 || !pdpt || !pd) {
        if (pml4) page_free(pml4);
        if (pdpt) page_free(pdpt);
        if (pd) page_free(pd);
        return NULL;
    }
    pml4[0] = (u64)pdpt | P | W | U;
    pdpt[0] = (u64)pd_noyau | P | W;
    pdpt[1] = (u64)pd | P | W | U;
    return pml4;
}
static u64 *entree(u64 *pml4, u64 va, int cree)
{
    if (va < USER_BASE || va >= USER_TOP) return NULL;
    u64 *pdpt = ADR(pml4[0]), *pd = ADR(pdpt[1]);
    u64 i = (va >> 21) & 511;
    if (!(pd[i] & P)) {
        if (!cree) return NULL;
        u64 *pt = page_alloc();
        if (!pt) return NULL;
        pd[i] = (u64)pt | P | W | U;
    }
    return ADR(pd[i]) + ((va >> 12) & 511);
}
/* garantit une page utilisateur a l'adresse va ; ne retire jamais un droit d'ecriture */
int vm_map(u64 *pml4, u64 va, int ecriture)
{
    u64 *e = entree(pml4, va, 1);
    if (!e) return -ENOMEM;
    if (!(*e & P)) {
        void *p = page_alloc();
        if (!p) return -ENOMEM;
        *e = (u64)p | P | U;
    }
    if (ecriture) *e |= W;
    return 0;
}
void vm_detruit(u64 *pml4)
{
    u64 *pdpt = ADR(pml4[0]), *pd = ADR(pdpt[1]);
    for (int i = 0; i < 512; i++) if (pd[i] & P) {
        u64 *pt = ADR(pd[i]);
        for (int j = 0; j < 512; j++) if (pt[j] & P) page_free(ADR(pt[j]));
        page_free(pt);
    }
    page_free(pd); page_free(pdpt); page_free(pml4);
}
/* copie pour fork : les pages partagees restent communes, les autres sont dupliquees (pas de copie a l'ecriture) */
int vm_copie(u64 *dst, u64 *src)
{
    u64 *spd = ADR(ADR(src[0])[1]);
    for (u64 i = 0; i < 512; i++) if (spd[i] & P) {
        u64 *pt = ADR(spd[i]);
        for (u64 j = 0; j < 512; j++) if (pt[j] & P) {
            u64 va = USER_BASE + (i << 21) + (j << 12);
            u64 *e = entree(dst, va, 1);
            if (!e) return -ENOMEM;
            if (pt[j] & PARTAGE) { page_ref(ADR(pt[j])); *e = pt[j]; continue; }
            void *p = page_alloc();
            if (!p) return -ENOMEM;
            memcpy(p, ADR(pt[j]), PAGE);
            *e = (u64)p | (pt[j] & 0xFFF);
        }
    }
    return 0;
}
static u64 bits(int prot, int partage) { return P | (prot ? U : 0) | ((prot & PROT_WRITE) ? W : 0) | (partage ? PARTAGE : 0); }
/* projette la page physique phys, dont l'appelant cede une reference */
int vm_pose(u64 *pml4, u64 va, u64 phys, int prot, int partage)
{
    u64 *e = entree(pml4, va, 1);
    if (!e) return -ENOMEM;
    if (*e & P) page_free(ADR(*e));
    *e = phys | bits(prot, partage);
    return 0;
}
void vm_retire(u64 *pml4, u64 va)
{
    u64 *e = entree(pml4, va, 0);
    if (e && (*e & P)) { page_free(ADR(*e)); *e = 0; }
}
void vm_droits(u64 *pml4, u64 va, int prot)
{
    u64 *e = entree(pml4, va, 0);
    if (e && (*e & P)) *e = (u64)ADR(*e) | bits(prot, (*e & PARTAGE) != 0);
}
void vm_active(u64 *pml4) { __asm__ volatile("mov %0,%%cr3" :: "r"(pml4) : "memory"); }
void vm_noyau(void) { vm_active(pml4_noyau); }
u64 vm_phys(u64 *pml4, u64 va, int ecriture)
{
    u64 *e = entree(pml4, va, 0);
    if (!e || !(*e & P) || (ecriture && !(*e & W))) return 0;
    return (u64)ADR(*e) | (va & (PAGE - 1));
}
/* toute adresse passee par un programme est verifiee page par page avant usage */
int user_ok(u64 va, u64 n, int ecriture)
{
    if (va < USER_BASE || va >= USER_TOP || n > USER_TOP - va) return 0;
    for (u64 a = va & ~(PAGE - 1); a < va + n; a += PAGE)
    {
        u64 *e = entree(cur->pml4, a, 0);
        if ((!e || !(*e & P)) && faute_page(a, ecriture) == 1) e = entree(cur->pml4, a, 0);
        if (!e || !(*e & P) || !(*e & U) || (ecriture && !(*e & W))) return 0;
    }
    return 1;
}
int copyin(void *d, u64 s, u64 n) { if (!user_ok(s, n, 0)) return -EFAULT; memcpy(d, (void *)s, n); return 0; }
int copyout(u64 d, const void *s, u64 n) { if (!user_ok(d, n, 1)) return -EFAULT; memcpy((void *)d, s, n); return 0; }
int copyinstr(char *d, u64 s, u64 max)
{
    for (u64 i = 0; i < max; i++) {
        if ((i == 0 || !((s + i) & (PAGE - 1))) && !user_ok(s + i, 1, 0)) return -EFAULT;
        if (!(d[i] = *(char *)(s + i))) return (int)i;
    }
    return -ENAMETOOLONG;
}
