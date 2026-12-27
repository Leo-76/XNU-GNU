#include "libc.h"
int dup(int f) { return S(SYS_dup, f, 0, 0); }
