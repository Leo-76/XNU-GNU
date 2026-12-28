#include "k.h"
void *memcpy(void *d, const void *s, u64 n) { u8 *a = d; const u8 *b = s; while (n--) *a++ = *b++; return d; }
void *memmove(void *d, const void *s, u64 n)
{
    u8 *a = d; const u8 *b = s;
    if (a < b) while (n--) *a++ = *b++; else while (n--) a[n] = b[n];
    return d;
}
void *memset(void *d, int v, u64 n) { u8 *a = d; while (n--) *a++ = (u8)v; return d; }
int memcmp(const void *x, const void *y, u64 n)
{
    const u8 *a = x, *b = y;
    for (; n; n--, a++, b++) if (*a != *b) return *a - *b;
    return 0;
}
u64 strlen(const char *s) { u64 n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return (u8)*a - (u8)*b; }
void strlcpy(char *d, const char *s, u64 n) { if (!n) return; while (--n && *s) *d++ = *s++; *d = 0; }

static void nombre(u64 v, int base)
{
    char t[24]; int i = 0;
    do t[i++] = "0123456789abcdef"[v % base]; while (v /= base);
    while (i) console_putc(t[--i]);
}
void kprintf(const char *f, ...)
{
    __builtin_va_list a; __builtin_va_start(a, f);
    for (; *f; f++) {
        if (*f != '%') { console_putc(*f); continue; }
        switch (*++f) {
        case 's': { const char *s = __builtin_va_arg(a, const char *); while (*s) console_putc(*s++); break; }
        case 'd': { long v = __builtin_va_arg(a, int); if (v < 0) { console_putc('-'); v = -v; } nombre(v, 10); break; }
        case 'u': nombre(__builtin_va_arg(a, u64), 10); break;
        case 'x': nombre(__builtin_va_arg(a, u64), 16); break;
        default: console_putc(*f);
        }
    }
    __builtin_va_end(a);
}
void panique(const char *m)
{
    __asm__ volatile("cli");
    kprintf("\n*** PANIQUE du noyau : %s ***\n", m);
    for (;;) __asm__ volatile("hlt");
}
