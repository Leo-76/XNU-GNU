/* XNU : les deux descripteurs reviennent dans rax et rdx */
#include "libc.h"
int pipe(int fd[2])
{
    long second; int retenue;
    long r = __xnu(code_xnu(SYS_pipe), 0, 0, 0, 0, 0, &second, &retenue);
    if (retenue) { errno = (int)errno_interne(r); return -1; }
    fd[0] = (int)r; fd[1] = (int)second;
    return 0;
}
