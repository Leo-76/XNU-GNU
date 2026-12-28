#include "libc.h"
int execvp(const char *n, char *const *a)
{
    if (strchr(n, '/')) return execve(n, a, environ);
    char p[PATH_MAX]; const char *d = getenv("PATH"); if (!d) d = "/bin";
    while (*d) {
        const char *f = strchr(d, ':'); int l = f ? (int)(f - d) : (int)strlen(d);
        if (l < PATH_MAX - 2) { memcpy(p, d, l); p[l] = '/'; snprintf(p + l + 1, sizeof p - l - 1, "%s", n); execve(p, a, environ); if (errno != ENOENT) return -1; }
        d += l + (f != NULL);
    }
    errno = ENOENT;
    return -1;
}
