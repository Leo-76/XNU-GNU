#include "libc.h"
int setpgid(int p, int g) { return S(SYS_setpgid, p, g, 0); }
