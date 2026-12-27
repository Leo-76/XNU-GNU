#include "libc.h"
int setsid(void) { return S(SYS_setsid, 0, 0, 0); }
