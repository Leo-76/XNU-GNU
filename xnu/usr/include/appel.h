/* Appel systeme « facon XNU » : rax = classe et numero BSD, erreur signalee par la retenue
   (errno BSD positif), seconde valeur dans rdx. Rend -errno interne a la bibliotheque. */
#ifndef APPEL_H
#define APPEL_H
#include "numeros.h"
static inline long __xnu(long code, long a, long b, long c, long d, long e, long *second, int *retenue)
{
    register long r10 __asm__("r10") = d;
    register long r8 __asm__("r8") = e;
    long r = code, x = c;
    unsigned char cf;
    __asm__ volatile("syscall; setc %1" : "+a"(r), "=qm"(cf), "+d"(x) : "D"(a), "S"(b), "r"(r10), "r"(r8) : "rcx", "r11", "cc", "memory");
    *second = x;
    *retenue = cf;
    return r;
}
static inline long __appel(long n, long a, long b, long c, long d, long e)
{
    long second;
    int retenue;
    long r = __xnu(code_xnu(n), a, b, c, d, e, &second, &retenue);
    return retenue ? -errno_interne(r) : r;
}
#endif
