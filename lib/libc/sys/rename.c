#include "libc.h"
int rename(const char *a, const char *b) { return S(SYS_rename, a, b, 0); }
