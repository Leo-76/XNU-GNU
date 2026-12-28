#include "libc.h"
long lseek(int f, long d, int o) { return S(SYS_lseek, f, d, o); }
