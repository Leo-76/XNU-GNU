#include "libc.h"
int main(void) { char d[PATH_MAX]; if (!getcwd(d, sizeof d)) { erreur("pwd", "."); return 1; } puts_(d); return 0; }
