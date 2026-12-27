#include "libc.h"
int chmod(const char *p, int m) { return S(SYS_chmod, p, m, 0); }
