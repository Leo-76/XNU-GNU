#include "libc.h"
int open(const char *p, int f, ...) { va_list a; va_start(a, f); int m = (f & O_CREAT) ? va_arg(a, int) : 0; va_end(a); return S(SYS_open, p, f, m); }
