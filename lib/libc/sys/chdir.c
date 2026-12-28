#include "libc.h"
int chdir(const char *p) { return S(SYS_chdir, p, 0, 0); }
