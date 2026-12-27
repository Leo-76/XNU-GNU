#include "hote.h"
#include "pdp11.h"

/* ---------- chargement d'un a.out ---------- */
static u16 mot_fichier(const u8 *p) { return p[0] | p[1] << 8; }

static int lit_tout(int f, u8 *d, int n)
{
    int fait = 0, k;
    while (fait < n && (k = read(f, d + fait, n - fait)) > 0) fait += k;
    return fait;
}
int charge(const char *chemin, int argc, char **argv, int envc, char **env)
{
    int f = open(chemin, O_RDONLY);
    if (f < 0) return ENOENT;
    u8 e[16];
    static u8 image[1 << 18];
    if (lit_tout(f, e, 16) != 16) { close(f); return ENOEXEC; }
    u16 magic = mot_fichier(e), text = mot_fichier(e + 2), data = mot_fichier(e + 4),
        bss = mot_fichier(e + 6), entree = mot_fichier(e + 10);
    if (magic != 0407 && magic != 0410 && magic != 0411) { close(f); return ENOEXEC; }
    int n = lit_tout(f, image, text + data);
    close(f);
    if (n != text + data) return ENOEXEC;

    u32 base = magic == 0410 ? (text + 8191u) & ~8191u : magic == 0407 ? text : 0;
    if (base + data + bss > 0xF000) return ENOMEM;
    memset(mem_i, 0, sizeof mem_i);
    memset(mem_d, 0, sizeof mem_d);
    separes = magic == 0411;
    memcpy(separes ? mem_i : mem_d, image, text);
    memcpy(mem_d + base, image + text, data);
    brk_haut = (base + data + bss + 63) & ~63u;

    /* pile, comme le noyau V7 : les chaînes à la suite tout en haut (la première à une
       adresse paire, car crt0 écrit un mot juste avant), puis argc, argv, 0, env, 0 */
    u16 pa[128], pe[128];
    u32 total = 0;
    for (int i = 0; i < argc; i++) total += strlen(argv[i]) + 1;
    for (int i = 0; i < envc; i++) total += strlen(env[i]) + 1;
    total = (total + 1) & ~1u;
    if (total > 20000) return E2BIG;
    u16 haut = 0x10000 - 2 - total, p = haut;
    for (int i = 0; i < argc; i++) { pa[i] = p; strcpy((char *)mem_d + p, argv[i]); p += strlen(argv[i]) + 1; }
    for (int i = 0; i < envc; i++) { pe[i] = p; strcpy((char *)mem_d + p, env[i]); p += strlen(env[i]) + 1; }
    u16 sp = haut - 2 * (v6 ? argc + 2 : argc + envc + 3);
    pile_bas = (sp & ~63u) - 1024;
    memset(r, 0, sizeof r);
    N = Z = V = C = 0;
    r[6] = sp;
    r[7] = entree;
    ecrit_d(sp, argc); sp += 2;
    for (int i = 0; i < argc; i++) { ecrit_d(sp, pa[i]); sp += 2; }
    if (v6) { ecrit_d(sp, 0177777); return 0; }   /* V6 : argv finit par -1, pas d'environnement */
    ecrit_d(sp, 0); sp += 2;
    for (int i = 0; i < envc; i++) { ecrit_d(sp, pe[i]); sp += 2; }
    ecrit_d(sp, 0);
    return 0;
}

