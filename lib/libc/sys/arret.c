#include "libc.h"
int arret(void) { return S(SYS_arret, 0, 0, 0); }
