#include "libc.h"
int stat(const char *p, struct stat *s) { return S(SYS_stat, p, s, 0); }
