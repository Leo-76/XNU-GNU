#include "libc.h"
int uname(struct utsname *u) { return S(SYS_uname, u, 0, 0); }
