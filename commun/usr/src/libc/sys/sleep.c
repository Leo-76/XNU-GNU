#include "libc.h"
unsigned sleep(unsigned s) { struct timespec t = { s, 0 }; nanosleep(&t); return 0; }
