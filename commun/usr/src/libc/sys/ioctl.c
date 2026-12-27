#include "libc.h"
int ioctl(int f, int r, void *a) { return S(SYS_ioctl, f, r, a); }
