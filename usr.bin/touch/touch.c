#include "libc.h"
int main(int ac, char **av)
{
    int r = 0;
    for (int i = 1; i < ac; i++) if (utime(av[i], NULL)) {
        int f = open(av[i], O_WRONLY | O_CREAT, 0666);
        if (f < 0) erreur("touch", av[i]), r = 1; else close(f);
    }
    return r;
}
