#include "libc.h"
int getgid(void) { return S(SYS_getgid, 0, 0, 0); }
