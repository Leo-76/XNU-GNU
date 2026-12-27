#include "libc.h"
int link(const char *a, const char *b) { return S(SYS_link, a, b, 0); }
