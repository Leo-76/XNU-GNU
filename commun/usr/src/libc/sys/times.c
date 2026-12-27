#include "libc.h"
int times(struct tms *t) { return S(SYS_times, t, 0, 0); }
