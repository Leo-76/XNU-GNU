#include "libc.h"
char *getcwd(char *b, size_t n) { return S(SYS_getcwd, b, n, 0) < 0 ? NULL : b; }
