#include "libc.h"
int nanosleep(const struct timespec *t) { return S(SYS_nanosleep, t, 0, 0); }
