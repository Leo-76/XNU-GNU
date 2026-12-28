#include "libc.h"
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return (u8)*a - (u8)*b; }
int strncmp(const char *a, const char *b, size_t n) { while (n && *a && *a == *b) a++, b++, n--; return n ? (u8)*a - (u8)*b : 0; }
char *strchr(const char *s, int c) { for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return NULL; } }
char *strrchr(const char *s, int c) { const char *r = NULL; for (;; s++) { if (*s == (char)c) r = s; if (!*s) return (char *)r; } }
char *strstr(const char *s, const char *m) { size_t n = strlen(m); if (!n) return (char *)s; for (; *s; s++) if (!strncmp(s, m, n)) return (char *)s; return NULL; }
void *memcpy(void *d, const void *s, size_t n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, size_t n) { char *a = d; while (n--) *a++ = (char)c; return d; }
int atoi(const char *s) { int v = 0, neg = *s == '-'; if (neg) s++; while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0'; return neg ? -v : v; }
char *strcpy(char *d, const char *s) { char *a = d; while ((*a++ = *s++)) { } return d; }
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
char *strsep(char **p, const char *sep)
{
    char *d = *p, *f;
    if (!d) return NULL;
    for (f = d; *f && !strchr(sep, *f); f++) { }
    if (*f) *f++ = 0, *p = f; else *p = NULL;
    return d;
}
