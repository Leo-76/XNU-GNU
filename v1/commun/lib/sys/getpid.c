#include "libc.h"
int getpid(void) { return S(SYS_getpid, 0, 0, 0); }
