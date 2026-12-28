#include "libc.h"
long write(int f, const void *b, size_t n) { return S(SYS_write, f, b, n); }
