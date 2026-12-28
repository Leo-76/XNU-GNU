#include "libc.h"
int procliste(struct procinfo *p, int n) { return S(SYS_procliste, p, n, 0); }
