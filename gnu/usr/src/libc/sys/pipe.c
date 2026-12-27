/* GNU/Linux : le noyau ecrit les deux descripteurs dans le tableau */
#include "libc.h"
int pipe(int fd[2]) { return S(SYS_pipe, fd, 0, 0); }
