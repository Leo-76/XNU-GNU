#include "libc.h"
int umask(int m) { return S(SYS_umask, m, 0, 0); }
