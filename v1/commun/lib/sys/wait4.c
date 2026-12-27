#include "libc.h"
int wait4(int p, int *st, int o) { return S(SYS_wait4, p, st, o); }
