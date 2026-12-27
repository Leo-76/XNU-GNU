/* GNU/Linux : le noyau rend 0 dans rax chez l'enfant, rien a corriger */
#include "libc.h"
int fork(void) { return S(SYS_fork, 0, 0, 0); }
