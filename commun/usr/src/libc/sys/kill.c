#include "libc.h"
int kill(int p, int s) { return S(SYS_kill, p, s, 0); }
