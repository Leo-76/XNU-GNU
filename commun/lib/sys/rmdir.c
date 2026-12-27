#include "libc.h"
int rmdir(const char *p) { return S(SYS_rmdir, p, 0, 0); }
