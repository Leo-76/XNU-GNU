#include "libc.h"
int dup2(int a, int b) { return S(SYS_dup2, a, b, 0); }
