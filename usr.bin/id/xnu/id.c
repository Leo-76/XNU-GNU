/* a la BSD, le groupe 0 s'appelle wheel */
#include "libc.h"
int main(void)
{
    printf("uid=%d(%s) gid=%d(%s)\n", getuid(), getuid() ? "invite" : "root", getgid(), getgid() ? "invite" : "wheel");
    return 0;
}
