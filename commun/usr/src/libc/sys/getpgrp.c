#include "libc.h"
int getpgrp(void) { return S(SYS_getpgrp, 0, 0, 0); }
