#include "libc.h"
__attribute__((noreturn)) void _exit(int c) { for (;;) __appel(SYS_exit, c, 0, 0, 0, 0); }
void exit(int c) { _exit(c); }
