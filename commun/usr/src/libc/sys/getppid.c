#include "libc.h"
int getppid(void) { return S(SYS_getppid, 0, 0, 0); }
