#include "libc.h"
int close(int f) { return S(SYS_close, f, 0, 0); }
