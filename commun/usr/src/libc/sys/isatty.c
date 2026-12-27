#include "libc.h"
int isatty(int f) { struct termios t; return ioctl(f, TCGETS, &t) == 0; }
