#include "libc.h"
int unlink(const char *p) { return S(SYS_unlink, p, 0, 0); }
