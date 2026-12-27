/* allocation sans liberation : les programmes sont courts, le shell travaille dans des fils */
#include "libc.h"
void *malloc(size_t n)
{
    static char *haut, *fin;
    n = (n + 15) & ~15UL;
    if (!haut) haut = fin = (char *)__appel(SYS_brk, 0, 0, 0, 0, 0);
    if (haut + n > fin) {
        char *but = haut + n + 65536;
        if ((char *)__appel(SYS_brk, (long)but, 0, 0, 0, 0) != but) { dprintf(2, "plus de memoire\n"); _exit(2); }
        fin = but;
    }
    void *p = haut; haut += n;
    return p;
}
char *strdup(const char *s) { size_t n = strlen(s) + 1; return memcpy(malloc(n), s, n); }
