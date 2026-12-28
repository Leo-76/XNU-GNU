#include "libc.h"
#define NENV 64
static char *table[NENV + 1];
static int cherche(const char *n)
{
    size_t l = strlen(n);
    for (int i = 0; environ[i]; i++) if (!strncmp(environ[i], n, l) && environ[i][l] == '=') return i;
    return -1;
}
char *getenv(const char *n) { int i = cherche(n); return i < 0 ? NULL : strchr(environ[i], '=') + 1; }
static void copie_table(void)
{
    if (environ == table) return;
    int i = 0;
    for (; environ[i] && i < NENV; i++) table[i] = environ[i];
    table[i] = NULL; environ = table;
}
int setenv(const char *n, const char *v)
{
    copie_table();
    size_t l = strlen(n) + strlen(v) + 2;
    char *s = malloc(l); snprintf(s, l, "%s=%s", n, v);
    int i = cherche(n);
    if (i < 0) { for (i = 0; table[i]; i++) { } if (i >= NENV) return -1; table[i + 1] = NULL; }
    table[i] = s;
    return 0;
}
void unsetenv(const char *n)
{
    copie_table();
    int i = cherche(n);
    if (i >= 0) for (; table[i]; i++) table[i] = table[i + 1];
}
