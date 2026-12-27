/* printf reduit : %s %c %d %ld %u %lu %x %o, largeur, '-' et '0' */
#include "libc.h"
struct sortie { char *s; size_t n, cap; int fd; };
static void pose(struct sortie *o, char c)
{
    if (o->fd >= 0 && o->n == o->cap) { write(o->fd, o->s, o->n); o->n = 0; }
    if (o->n < o->cap) o->s[o->n++] = c;
}
static void champ(struct sortie *o, const char *s, int larg, int gauche, char bourre)
{
    int n = (int)strlen(s);
    while (!gauche && larg-- > n) pose(o, bourre);
    while (*s) pose(o, *s++);
    while (gauche && larg-- > n) pose(o, ' ');
}
static void format(struct sortie *o, const char *f, va_list a)
{
    for (; *f; f++) {
        if (*f != '%') { pose(o, *f); continue; }
        int gauche = 0, larg = 0, lon = 0; char bourre = ' ', t[32];
        for (f++; *f == '-' || *f == '0'; f++) if (*f == '-') gauche = 1; else bourre = '0';
        while (*f >= '0' && *f <= '9') larg = larg * 10 + *f++ - '0';
        while (*f == 'l' || *f == 'z') lon = 1, f++;
        if (*f == 's') { const char *s = va_arg(a, const char *); champ(o, s ? s : "(nul)", larg, gauche, ' '); }
        else if (*f == 'c') { t[0] = (char)va_arg(a, int); t[1] = 0; champ(o, t, larg, gauche, ' '); }
        else if (*f == 'd' || *f == 'u' || *f == 'x' || *f == 'o') {
            unsigned long v; int neg = 0, base = *f == 'x' ? 16 : *f == 'o' ? 8 : 10;
            if (*f == 'd') { long s = lon ? va_arg(a, long) : va_arg(a, int); neg = s < 0; v = neg ? -(unsigned long)s : (unsigned long)s; }
            else v = lon ? va_arg(a, unsigned long) : va_arg(a, unsigned);
            char *p = t + sizeof t; *--p = 0;
            do *--p = "0123456789abcdef"[v % base]; while (v /= base);
            if (neg) *--p = '-';
            champ(o, p, larg, gauche, bourre);
        } else if (*f) pose(o, *f);
        else break;
    }
}
static int vdprintf_(int fd, const char *f, va_list a)
{
    char t[512]; struct sortie o = { t, 0, sizeof t, fd };
    format(&o, f, a);
    if (o.n) write(fd, t, o.n);
    return 0;
}
int printf(const char *f, ...) { va_list a; va_start(a, f); vdprintf_(1, f, a); va_end(a); return 0; }
int dprintf(int fd, const char *f, ...) { va_list a; va_start(a, f); vdprintf_(fd, f, a); va_end(a); return 0; }
int snprintf(char *s, size_t n, const char *f, ...)
{
    struct sortie o = { s, 0, n ? n - 1 : 0, -1 };
    va_list a; va_start(a, f); format(&o, f, a); va_end(a);
    if (n) s[o.n] = 0;
    return (int)o.n;
}
void puts_(const char *s) { write(1, s, strlen(s)); write(1, "\n", 1); }
void erreur(const char *qui, const char *quoi)
{
    static const struct { int e; const char *t; } noms[] = {
        { ENOENT, "fichier ou dossier introuvable" }, { EEXIST, "existe deja" }, { EACCES, "acces refuse" },
        { EPERM, "operation non permise" }, { ENOTDIR, "n'est pas un dossier" }, { EISDIR, "est un dossier" },
        { ENOTEMPTY, "dossier non vide" }, { ESRCH, "processus introuvable" }, { ENOSYS, "appel inconnu" }, { EBADF, "descripteur invalide" } };
    for (int i = 0; i < 10; i++) if (noms[i].e == errno) { dprintf(2, "%s: %s: %s\n", qui, quoi, noms[i].t); return; }
    dprintf(2, "%s: %s: erreur %d\n", qui, quoi, errno);
}
