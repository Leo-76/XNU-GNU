#include "libc.h"
int main(void)
{
    static struct procinfo p[64];
    int n = procliste(p, 64);
    printf("  PID  PPID  NOM\n");
    for (int i = 0; i < n; i++) printf("%5d %5d  %s%s\n", p[i].pid, p[i].ppid, p[i].nom, p[i].zombie ? " (zombie)" : "");
    return 0;
}
