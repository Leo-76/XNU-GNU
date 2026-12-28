#include "gnu.h"
int main(int ac, char **av)
{
    usage_gnu(ac, av, "echo [-n] [-e] [TEXTE]...\n  -n  sans saut de ligne\n  -e  interprete \\n \\t \\\\");
    int i = 1, nl = 1, e = 0;
    for (; i < ac; i++) { if (!strcmp(av[i], "-n")) nl = 0; else if (!strcmp(av[i], "-e")) e = 1; else break; }
    for (int premier = i; i < ac; i++) {
        if (i > premier) write(1, " ", 1);
        for (const char *p = av[i]; *p; p++) {
            char c = *p;
            if (e && c == '\\' && p[1]) { c = *++p; if (c == 'n') c = '\n'; else if (c == 't') c = '\t'; }
            write(1, &c, 1);
        }
    }
    if (nl) write(1, "\n", 1);
    return 0;
}
