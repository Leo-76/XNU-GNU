/* Les appels dont le format differe en V6 : stat et fstat (36 octets), seek (16 bits),
   sleep, dup sans variante, exec sans environnement. */
#include "hote.h"
#include "pdp11.h"

static void range_stat6(u16 a, const struct stat *s, int dossier)
{
    unsigned m = s->st_mode & 07777;
    if (dossier || S_ISDIR(s->st_mode)) m |= 040000;
    else if (S_ISCHR(s->st_mode)) m |= 020000;
    u32 taille = (u32)s->st_size;
    ecrit_d(a, 0); ecrit_d(a + 2, numero_inode(s->st_ino)); ecrit_d(a + 4, 0100000 | m);
    ecrit_d(a + 6, s->st_nlink & 255);                        /* nlink, uid */
    ecrit_d(a + 8, (taille >> 16 & 255) << 8);                /* gid, size0 */
    ecrit_d(a + 10, taille & 0xFFFF);
    for (int i = 0; i < 8; i++) ecrit_d(a + 12 + 2 * i, 0);
    long_pdp(a + 28, (u32)s->st_atime); long_pdp(a + 32, (u32)s->st_mtime);
}
static void rend(int err, int res) { C = err != 0; r[0] = err ? err : res; }

void appel_v6(int num, const u16 *a)
{
    struct stat st;
    switch (num) {
    case 11: {                                        /* exec(nom, argv) */
        static char zone[8192]; static char *av[128];
        char chemin[1600], *z = zone; int ac = 0;
        snprintf(chemin, sizeof chemin, "%s", chemin_hote(a[0]));
        for (u16 p = a[1]; lit_d(p) && ac < 127; p += 2, ac++) {
            u16 s = lit_d(p); av[ac] = z;
            while (mem_d[s] && z < zone + sizeof zone - 2) *z++ = mem_d[s++];
            *z++ = 0;
        }
        if (stat(chemin, &st)) { rend(ENOENT, 0); return; }
        if (!S_ISREG(st.st_mode) || !(st.st_mode & 0111)) { rend(EACCES, 0); return; }
        int e = charge(chemin, ac, av, 0, 0);
        if (e) { rend(e, 0); return; }
        for (int s = 1; s < 16; s++) if (gestionnaire[s] && !(gestionnaire[s] & 1)) installe(s, 0);
        return;
    }
    case 18: if (stat(chemin_hote(a[0]), &st)) rend(ENOENT, 0); else { range_stat6(a[1], &st, 0); rend(0, 0); } return;
    case 28: if (fstat(r[0], &st)) rend(EBADF, 0); else { int f = r[0]; range_stat6(a[1], &st, est_dossier[f & 63]); rend(0, f); } return;
    case 19: {                                        /* seek(fd, position, origine) */
        int o = a[2], fd = a[0];
        long d = o % 3 == 0 ? (long)a[1] : (long)(short)a[1];
        if (o >= 3) d *= 512;
        rend(lseek(fd, d, o % 3) < 0 ? errno : 0, fd);
        return;
    }
    case 35: sleep(r[0]); rend(0, 0); return;
    case 41: { int n = dup(r[0]); if (n >= 0) est_dossier[n & 63] = est_dossier[r[0] & 63]; rend(n < 0 ? errno : 0, n); return; }
    }
}
