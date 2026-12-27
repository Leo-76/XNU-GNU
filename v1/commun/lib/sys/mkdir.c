#include "libc.h"
int mkdir(const char *p, int m) { return S(SYS_mkdir, p, m, 0); }
