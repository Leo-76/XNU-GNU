/* Systeme de fichiers persistant, monte sur /disque.
   Blocs de 4 Ko : superbloc, carte des blocs libres, table des inodes, donnees. Chaque inode a un
   bloc d'indirection (512 numeros), soit 2 Mo par fichier. Les inodes du disque occupent les
   cases NRAM a NINODE-1 de la table en memoire : les repertoires gardent ainsi les memes numeros
   d'un demarrage a l'autre. Ecriture immediate, sans journal : une coupure peut laisser le disque
   incoherent. Seul un disque vierge (premier bloc nul) est formate. */
#include "k.h"
#define NDISQUE (NINODE - NRAM)
#define BLOC_CARTE 1
#define NB_CARTE 2                      /* 65536 blocs : 256 Mo au plus */
#define BLOC_INODES (BLOC_CARTE + NB_CARTE)
#define NB_INODES_BLOCS 4
#define BLOC_DONNEES (BLOC_INODES + NB_INODES_BLOCS)
struct super { char magie[8]; u32 blocs, base; };
struct inode_disque { u32 mode, uid, gid, nlink, rdev, indirect; u64 size; time_t atime, mtime, ctime; u32 reserve[2]; };
_Static_assert(sizeof(struct inode_disque) * NDISQUE <= NB_INODES_BLOCS * PAGE, "table des inodes");

static u32 nblocs;
static u8 *carte[NB_CARTE];
static struct inode_disque *table;       /* NB_INODES_BLOCS pages contigues en memoire statique */
static u8 table_mem[NB_INODES_BLOCS * PAGE] __attribute__((aligned(PAGE)));
static u32 *indirects[NDISQUE];

static int lit(u32 b, void *d) { return ata_lit(b * 8, d, 8); }
static int ecrit(u32 b, const void *s) { return ata_ecrit(b * 8, s, 8); }
static void marque(u32 b, int pris)
{
    u8 *c = carte[b / 32768];
    if (pris) c[b % 32768 / 8] |= 1 << (b % 8); else c[b % 32768 / 8] &= ~(1 << (b % 8));
    ecrit(BLOC_CARTE + b / 32768, c);
}
static u32 bloc_libre(void)
{
    for (u32 b = BLOC_DONNEES; b < nblocs; b++) if (!(carte[b / 32768][b % 32768 / 8] & (1 << (b % 8)))) { marque(b, 1); return b; }
    return 0;
}
static int numero(struct inode *ip) { return (int)ip->ino - 1 - NRAM; }
static void ecrit_entree(int n) { u32 p = n * sizeof *table / PAGE; ecrit(BLOC_INODES + p, table_mem + p * PAGE); }
/* reporte l'inode memoire sur le disque */
void disque_inode(struct inode *ip)
{
    if (!ip->disque) return;
    int n = numero(ip);
    struct inode_disque *d = &table[n];
    if (!ip->utilise) {
        if (d->indirect) marque(d->indirect, 0);
        if (indirects[n]) page_free(indirects[n]), indirects[n] = NULL;
        memset(d, 0, sizeof *d);
    } else {
        d->mode = ip->mode; d->uid = ip->uid; d->gid = ip->gid; d->nlink = ip->nlink; d->rdev = ip->rdev;
        d->size = ip->size; d->atime = ip->atime; d->mtime = ip->mtime; d->ctime = ip->ctime;
    }
    ecrit_entree(n);
}
int disque_present(struct inode *ip, u64 p) { u32 *t = indirects[numero(ip)]; return t && t[p]; }
int disque_lit(struct inode *ip, u64 p, void *d) { return lit(indirects[numero(ip)][p], d); }
int disque_ecrit(struct inode *ip, u64 p, const void *s)
{
    int n = numero(ip);
    if (!indirects[n]) {
        u32 b = bloc_libre();
        if (!b || !(indirects[n] = page_alloc())) return -ENOSPC;
        table[n].indirect = b; ecrit(b, indirects[n]); ecrit_entree(n);
    }
    if (!indirects[n][p]) {
        u32 b = bloc_libre();
        if (!b) return -ENOSPC;
        if (ecrit(b, s)) return -EIO;
        indirects[n][p] = b;
        return ecrit(table[n].indirect, indirects[n]);
    }
    return ecrit(indirects[n][p], s);
}
/* rend les blocs au-dela de la taille */
void disque_tronque(struct inode *ip, u64 taille)
{
    int n = numero(ip), change = 0;
    if (!indirects[n]) return;
    for (u64 p = (taille + PAGE - 1) / PAGE; p < 512; p++) if (indirects[n][p]) marque(indirects[n][p], 0), indirects[n][p] = 0, change = 1;
    if (change) ecrit(table[n].indirect, indirects[n]);
}
/* reecrit tout ce qui est en memoire : les projections partagees ecrivent sans passer par write */
void disque_sync(void)
{
    if (!nblocs) return;
    for (int n = 0; n < NDISQUE; n++) {
        struct inode *ip = inode_numero(NRAM + n + 1);
        if (!ip->utilise || !ip->disque) continue;
        if (ip->pages && S_ISREG(ip->mode)) for (u64 p = 0; p * PAGE < ip->size; p++) if (ip->pages[p]) disque_ecrit(ip, p, (void *)ip->pages[p]);
        disque_inode(ip);
    }
    ata_vide_cache();
}
static int formate(u32 blocs)
{
    u8 *z = page_alloc();
    if (!z) return -ENOMEM;
    for (u32 b = 0; b < BLOC_DONNEES; b++) if (ecrit(b, z)) return -EIO;
    for (u32 b = 0; b < BLOC_DONNEES; b++) carte[0][b / 8] |= 1 << (b % 8);
    ecrit(BLOC_CARTE, carte[0]);
    nblocs = blocs;
    /* racine : . et .. ; le .. reel est traite au montage */
    struct inode *r = inode_numero(NRAM + 1);
    r->utilise = 1; r->disque = 1; r->ino = NRAM + 1; r->mode = S_IFDIR | 0755;
    r->atime = r->mtime = r->ctime = maintenant();
    disque_inode(r);
    if (dir_ajoute(r, ".", r) || dir_ajoute(r, "..", r)) return -EIO;
    struct super *s = (struct super *)z;
    memcpy(s->magie, "OSPFS01", 8); s->blocs = blocs; s->base = NRAM;
    int e = ecrit(0, z);
    ata_vide_cache();
    page_free(z);
    return e;
}
/* rend la racine du disque, ou NULL (pas de disque, ou contenu etranger laisse intact) */
struct inode *disque_monte(void)
{
    u32 secteurs = ata_init();
    if (!secteurs) return NULL;
    u32 blocs = secteurs / 8;
    if (blocs > NB_CARTE * 32768) blocs = NB_CARTE * 32768;
    if (blocs < BLOC_DONNEES + 8) return NULL;
    u8 *b0 = page_alloc();
    table = (struct inode_disque *)table_mem;
    for (int i = 0; i < NB_CARTE; i++) carte[i] = page_alloc();
    if (!b0 || !carte[1] || lit(0, b0)) return NULL;
    struct super *s = (struct super *)b0;
    if (memcmp(s->magie, "OSPFS01", 8)) {
        for (u64 i = 0; i < PAGE; i++) if (b0[i]) { kprintf("[noyau] disque : contenu inconnu, laisse intact\n"); return NULL; }
        if (formate(blocs)) { nblocs = 0; return NULL; }
        kprintf("[noyau] disque vierge formate (%u Mo), monte sur /disque\n", blocs / 256);
        return inode_numero(NRAM + 1);
    }
    if (s->base != NRAM || s->blocs > blocs) { kprintf("[noyau] disque : format incompatible, laisse intact\n"); return NULL; }
    nblocs = s->blocs;
    for (int i = 0; i < NB_CARTE; i++) lit(BLOC_CARTE + i, carte[i]);
    for (int i = 0; i < NB_INODES_BLOCS; i++) lit(BLOC_INODES + i, table_mem + i * PAGE);
    for (int n = 0; n < NDISQUE; n++) {
        struct inode_disque *d = &table[n];
        if (!d->mode) continue;
        if (d->indirect && d->indirect < nblocs && (indirects[n] = page_alloc())) lit(d->indirect, indirects[n]);
        struct inode *ip = inode_numero(NRAM + n + 1);
        ip->utilise = 1; ip->disque = 1; ip->ino = NRAM + n + 1; ip->mode = d->mode; ip->uid = d->uid; ip->gid = d->gid;
        ip->nlink = d->nlink; ip->rdev = d->rdev; ip->size = d->size; ip->atime = d->atime; ip->mtime = d->mtime; ip->ctime = d->ctime;
        if (!ip->nlink) { inode_tronque(ip, 0); ip->utilise = 0; disque_inode(ip); }   /* supprime mais encore ouvert a la coupure */
    }
    if (!silence) kprintf("[noyau] disque monte sur /disque (%u Mo)\n", nblocs / 256);
    return inode_numero(NRAM + 1);
}
/* pour statvfs : blocs de 4 Ko de la zone de donnees et inodes */
void disque_etat(u64 *blocs, u64 *libres, u64 *inodes, u64 *inodes_libres)
{
    *blocs = nblocs > BLOC_DONNEES ? nblocs - BLOC_DONNEES : 0; *libres = 0;
    for (u32 b = BLOC_DONNEES; b < nblocs; b++) *libres += !(carte[b / 32768][b % 32768 / 8] & (1 << (b % 8)));
    *inodes = NDISQUE; *inodes_libres = 0;
    for (int n = 0; n < NDISQUE; n++) *inodes_libres += !inode_numero(NRAM + n + 1)->utilise;
}
