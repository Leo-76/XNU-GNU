#include "libc.h"
int lstat(const char *p, struct stat *s) { return S(SYS_lstat, p, s, 0); }
