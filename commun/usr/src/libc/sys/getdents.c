#include "libc.h"
int getdents(int f, struct dirent *d, size_t n) { return S(SYS_getdents, f, d, n); }
