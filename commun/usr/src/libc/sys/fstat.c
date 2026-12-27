#include "libc.h"
int fstat(int f, struct stat *s) { return S(SYS_fstat, f, s, 0); }
