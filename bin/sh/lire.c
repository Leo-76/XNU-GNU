#include "sh.h"
/* une ligne sans le saut de ligne ; -1 a la fin */
int lire_ligne(int fd, char *l, int max)
{
    int n = 0; char c; long r;
    while ((r = read(fd, &c, 1)) == 1 && c != '\n') if (n < max - 1) l[n++] = c;
    if (r != 1 && !n) return -1;
    l[n] = 0;
    return n;
}
