#include "gnu.h"
int main(int ac, char **av)
{
    usage_gnu(ac, av, "id [-u]");
    if (ac > 1) { if (strcmp(av[1], "-u")) return option_inconnue("id", av[1]); printf("%d\n", getuid()); return 0; }
    printf("uid=%d%s gid=%d%s\n", getuid(), getuid() ? "" : "(root)", getgid(), getgid() ? "" : "(root)");
    return 0;
}
