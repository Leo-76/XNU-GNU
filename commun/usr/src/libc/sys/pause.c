#include "libc.h"
int pause(void) { return S(SYS_pause, 0, 0, 0); }
