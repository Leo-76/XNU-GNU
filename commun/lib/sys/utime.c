#include "libc.h"
int utime(const char *p, const struct utimbuf *t) { return S(SYS_utime, p, t, 0); }
