#include "libc.h"
int execve(const char *p, char *const *a, char *const *e) { return S(SYS_execve, p, a, e); }
