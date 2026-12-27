#include "libc.h"
unsigned alarm(unsigned s) { return S(SYS_alarm, s, 0, 0); }
