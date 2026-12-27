/* XNU : rdx = 1 chez l'enfant (rax y porte un pid), 0 chez le pere */
#include "libc.h"
int fork(void)
{
    long enfant; int retenue;
    long r = __xnu(code_xnu(SYS_fork), 0, 0, 0, 0, 0, &enfant, &retenue);
    if (retenue) { errno = (int)errno_interne(r); return -1; }
    return enfant ? 0 : (int)r;
}
