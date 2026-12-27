#include "libc.h"
long read(int f, void *b, size_t n) { return S(SYS_read, f, b, n); }
