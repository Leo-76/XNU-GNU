#include "libc.h"
int getuid(void) { return S(SYS_getuid, 0, 0, 0); }
