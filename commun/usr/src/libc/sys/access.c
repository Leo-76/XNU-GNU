#include "libc.h"
int access(const char *p, int m) { return S(SYS_access, p, m, 0); }
