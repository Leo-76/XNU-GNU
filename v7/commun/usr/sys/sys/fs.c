/* Systeme de fichiers hierarchique en memoire : inodes, repertoires, liens, droits */
#include "k.h"
static struct inode inodes[NINODE];
struct inode *racine;
static struct inode *point_montage, *racine_disque;
struct inode *inode_numero(u32 n) { return &inodes[n - 1]; }
struct entree { u32 ino; char nom[NAME_MAX + 1]; };     /* 64 octets ; ino 0 = case libre */

time_t maintenant(void) { return heure_boot + (tics + heure_frac) / HZ; }
u32 fs_nb_inodes(void) { u32 n = 0; for (int i = 0; i < NINODE; i++) n += inodes[i].utilise; return n; }

struct inode *ialloc(u32 mode, int disque)
{
    for (int i = disque ? NRAM : 0; i < (disque ? NINODE : NRAM); i++) if (!inodes[i].utilise) {
        struct inode *ip = &inodes[i];
        memset(ip, 0, sizeof *ip);
        ip->utilise = 1; ip->disque = disque; ip->ino = i + 1; ip->mode = mode;
        ip->atime = ip->mtime = ip->ctime = maintenant();
        if (cur) { ip->uid = cur->euid; ip->gid = cur->egid; }
        disque_inode(ip);
        return ip;
    }
    return NULL;
}
struct inode *iget(struct inode *ip) { ip->refs++; return ip; }
static void ilibere(struct inode *ip)
{
    if (ip->nlink || ip->refs) return;
    inode_tronque(ip, 0);
    if (ip->pages) page_free(ip->pages);
    ip->pages = NULL; ip->utilise = 0;
    disque_inode(ip);
}
void iput(struct inode *ip) { if (ip) { ip->refs--; ilibere(ip); } }

static u8 *page_de(struct inode *ip, u64 n, int cree)
{
    if (n >= 512) return NULL;
    if (!ip->pages) { if ((!cree && !ip->disque) || !(ip->pages = page_alloc())) return NULL; }
    if (!ip->pages[n]) {
        int sur_disque = ip->disque && disque_present(ip, n);
        if ((cree || sur_disque) && (ip->pages[n] = (u64)page_alloc()) && sur_disque) disque_lit(ip, n, (void *)ip->pages[n]);
    }
    return (u8 *)ip->pages[n];
}
u8 *inode_page(struct inode *ip, u64 n) { return page_de(ip, n, 1); }
long inode_lit(struct inode *ip, void *d, u64 off, u64 n)
{
    if (off >= ip->size) return 0;
    if (n > ip->size - off) n = ip->size - off;
    for (u64 fait = 0; fait < n;) {
        u64 o = (off + fait) % PAGE, k = PAGE - o;
        if (k > n - fait) k = n - fait;
        u8 *p = page_de(ip, (off + fait) / PAGE, 0);
        if (p) memcpy((u8 *)d + fait, p + o, k); else memset((u8 *)d + fait, 0, k);
        fait += k;
    }
    return (long)n;
}
long inode_ecrit(struct inode *ip, const void *s, u64 off, u64 n)
{
    u64 fait = 0;
    if (off >= 512 * PAGE && n) return -EFBIG;
    while (fait < n) {
        u64 o = (off + fait) % PAGE, k = PAGE - o;
        if (k > n - fait) k = n - fait;
        u8 *p = page_de(ip, (off + fait) / PAGE, 1);
        if (!p) break;
        memcpy(p + o, (const u8 *)s + fait, k);
        if (ip->disque && disque_ecrit(ip, (off + fait) / PAGE, p)) break;
        fait += k;
    }
    if (fait && off + fait > ip->size) ip->size = off + fait;
    if (fait) ip->mtime = ip->ctime = maintenant(), disque_inode(ip);
    return fait || !n ? (long)fait : -ENOSPC;
}
void inode_tronque(struct inode *ip, u64 taille)
{
    if (taille < ip->size) {
        if (ip->pages) for (u64 n = (taille + PAGE - 1) / PAGE; n < 512; n++)
            if (ip->pages[n]) { page_free((void *)ip->pages[n]); ip->pages[n] = 0; }
        if (ip->disque) disque_tronque(ip, taille);
        u8 *p = taille % PAGE ? page_de(ip, taille / PAGE, 0) : NULL;
        if (p) { memset(p + taille % PAGE, 0, PAGE - taille % PAGE); if (ip->disque) disque_ecrit(ip, taille / PAGE, p); }
    }
    ip->size = taille; ip->mtime = ip->ctime = maintenant();
    disque_inode(ip);
}

/* droits d'acces : masque de R_OK/W_OK/X_OK, identite effective */
int membre(u32 gid)
{
    if (cur->egid == gid) return 1;
    for (int i = 0; i < cur->ngroupes; i++) if (cur->groupes[i] == gid) return 1;
    return 0;
}
int permission(struct inode *ip, int masque)
{
    if (!cur) return 0;          /* installation au demarrage */
    if (cur->euid == 0) {
        if ((masque & X_OK) && !S_ISDIR(ip->mode) && !(ip->mode & 0111)) return -EACCES;
        return 0;
    }
    int bits = cur->euid == ip->uid ? ip->mode >> 6 : membre(ip->gid) ? ip->mode >> 3 : ip->mode;
    return (masque & ~bits & 7) ? -EACCES : 0;
}

int dir_cherche(struct inode *d, const char *nom, struct inode **res)
{
    struct entree e;
    for (u64 o = 0; o < d->size; o += sizeof e) {
        inode_lit(d, &e, o, sizeof e);
        if (e.ino && !strcmp(e.nom, nom)) { if (res) *res = &inodes[e.ino - 1]; return 0; }
    }
    return -ENOENT;
}
int dir_ajoute(struct inode *d, const char *nom, struct inode *ip)
{
    struct entree e; u64 o;
    for (o = 0; o < d->size; o += sizeof e) { inode_lit(d, &e, o, sizeof e); if (!e.ino) break; }
    memset(&e, 0, sizeof e); e.ino = ip->ino; strlcpy(e.nom, nom, sizeof e.nom);
    if (inode_ecrit(d, &e, o, sizeof e) != sizeof e) return -ENOSPC;
    ip->nlink++; ip->ctime = maintenant();
    disque_inode(ip);
    return 0;
}
static int dir_position(struct inode *d, const char *nom, u64 *pos, struct entree *e)
{
    for (u64 o = 0; o < d->size; o += sizeof *e) {
        inode_lit(d, e, o, sizeof *e);
        if (e->ino && !strcmp(e->nom, nom)) { *pos = o; return 0; }
    }
    return -ENOENT;
}
int dir_retire(struct inode *d, const char *nom)
{
    struct entree e; u64 o;
    if (dir_position(d, nom, &o, &e)) return -ENOENT;
    struct inode *ip = &inodes[e.ino - 1];
    memset(&e, 0, sizeof e);
    inode_ecrit(d, &e, o, sizeof e);
    ip->nlink--; ip->ctime = maintenant();
    disque_inode(ip);
    return 0;
}
int dir_vide(struct inode *d)
{
    struct entree e;
    for (u64 o = 0; o < d->size; o += sizeof e) {
        inode_lit(d, &e, o, sizeof e);
        if (e.ino && strcmp(e.nom, ".") && strcmp(e.nom, "..")) return 0;
    }
    return 1;
}

/* copie le composant suivant ; renvoie la suite, NULL s'il n'y en a plus */
static const char *composant(const char *p, char *nom, int *trop)
{
    while (*p == '/') p++;
    if (!*p) return NULL;
    int n = 0;
    while (*p && *p != '/') { if (n < NAME_MAX) nom[n++] = *p; else *trop = 1; p++; }
    nom[n] = 0;
    while (*p == '/') p++;
    return p;
}
/* mode : SUIT (le dernier lien symbolique aussi), PARENT, ou LIEN (le dernier lien n'est pas suivi).
   Les liens rencontres en chemin sont toujours suivis, sauf si la barre finale manque en mode LIEN. */
enum { SUIT, PARENT, LIEN };
static int resout(const char *p, int mode, struct inode **res, char *nom)
{
    static char tampons[2][PATH_MAX];       /* le noyau n'est pas preemptible */
    int lequel = 0, liens = 0;
    if (!*p) return -ENOENT;
    struct inode *ip = *p == '/' ? racine : cur ? cur->cwd : racine;
    if (cur && *p != '/') for (int k = 0; k < 2; k++) if (cur->at_chemin[k] == p && cur->at_base[k]) ip = cur->at_base[k];
    int trop = 0, barre = p[strlen(p) - 1] == '/'; const char *suite;
    while ((suite = composant(p, nom, &trop))) {
        if (trop) return -ENAMETOOLONG;
        if (!S_ISDIR(ip->mode)) return -ENOTDIR;
        if (cur && permission(ip, X_OK)) return -EACCES;
        if (mode == PARENT && !*suite) { *res = ip; return 0; }
        struct inode *dir = ip;
        if (ip == racine_disque && ip && !strcmp(nom, "..")) ip = racine;   /* sortie du disque */
        else if (dir_cherche(ip, nom, &ip)) return -ENOENT;
        else if (ip == point_montage && racine_disque) ip = racine_disque;
        p = suite;
        if (S_ISLNK(ip->mode) && (*suite || barre || mode != LIEN)) {
            /* le chemin devient : contenu du lien, puis ce qui restait a parcourir */
            if (++liens > SYMLOOP_MAX) return -ELOOP;
            char *t = tampons[lequel ^= 1];
            u64 n = ip->size, r = strlen(suite);
            if (n + r + 2 > PATH_MAX) return -ENAMETOOLONG;
            char reste[PATH_MAX];
            memcpy(reste, suite, r + 1);
            inode_lit(ip, t, 0, n);
            if (r || barre) t[n++] = '/';
            memcpy(t + n, reste, r + 1);
            if (!*t) return -ENOENT;
            p = t; ip = *t == '/' ? racine : dir;
        }
    }
    if (mode == PARENT) return -EEXIST;          /* le chemin est la racine */
    if (barre && !S_ISDIR(ip->mode)) return -ENOTDIR;
    *res = ip;
    return 0;
}
int namei(const char *p, struct inode **res) { char nom[NAME_MAX + 1]; return resout(p, SUIT, res, nom); }
int lnamei(const char *p, struct inode **res) { char nom[NAME_MAX + 1]; return resout(p, LIEN, res, nom); }
int nameiparent(const char *p, struct inode **res, char *nom) { return resout(p, PARENT, res, nom); }

/* prepare la creation d'une entree dans le repertoire parent */
static int nouveau_nom(const char *p, struct inode **d, char *nom)
{
    int r = nameiparent(p, d, nom);
    if (r) return r;
    if (!(*d)->nlink) return -ENOENT;                 /* repertoire deja supprime */
    if (!dir_cherche(*d, nom, NULL)) return -EEXIST;
    return permission(*d, W_OK | X_OK);
}
int fs_cree(const char *p, u32 mode, u32 rdev, struct inode **res)
{
    struct inode *d, *ip; char nom[NAME_MAX + 1];
    int r = nouveau_nom(p, &d, nom);
    if (r) return r;
    if (!(ip = ialloc(mode, d->disque))) return -ENOSPC;
    ip->rdev = rdev;
    if (d->mode & S_ISGID) ip->gid = d->gid;
    if ((r = dir_ajoute(d, nom, ip))) { ilibere(ip); return r; }
    if (res) *res = ip;
    return 0;
}
int fs_symlink(const char *contenu_, const char *p)
{
    struct inode *ip; u64 n = strlen(contenu_);
    if (!n) return -ENOENT;
    if (p[0] && p[strlen(p) - 1] == '/') return -ENOENT;
    int r = fs_cree(p, S_IFLNK | 0777, 0, &ip);
    if (r) return r;
    if (inode_ecrit(ip, contenu_, 0, n) != (long)n) { fs_unlink(p); return -ENOSPC; }
    return 0;
}
/* pour open(O_CREAT) : un lien final qui ne mene nulle part designe le fichier a creer */
int fs_suit_final(const char *p, char *res)
{
    u64 n = strlen(p);
    if (n >= PATH_MAX) return -ENAMETOOLONG;
    memcpy(res, p, n + 1);
    if (cur) for (int k = 0; k < 2; k++) if (cur->at_chemin[k] == p) cur->at_chemin[k] = res;   /* meme point de depart */
    for (int k = 0; k <= SYMLOOP_MAX; k++) {
        struct inode *ip;
        if (lnamei(res, &ip) || !S_ISLNK(ip->mode)) return 0;
        u64 base = strlen(res), l = ip->size;
        while (base && res[base - 1] != '/') base--;
        char t[PATH_MAX];
        if (l >= PATH_MAX) return -ENAMETOOLONG;
        inode_lit(ip, t, 0, l); t[l] = 0;
        if (*t == '/') base = 0;
        if (base + l >= PATH_MAX) return -ENAMETOOLONG;
        memcpy(res + base, t, l + 1);
    }
    return -ELOOP;
}
int fs_mkdir(const char *p, u32 mode)
{
    struct inode *d, *ip; char nom[NAME_MAX + 1];
    int r = fs_cree(p, S_IFDIR | mode, 0, &ip);
    if (r) return r;
    nameiparent(p, &d, nom);
    if (dir_ajoute(ip, ".", ip) || dir_ajoute(ip, "..", d)) return -ENOSPC;
    return 0;
}
int fs_link(const char *ancien, const char *neuf)
{
    struct inode *ip, *d; char nom[NAME_MAX + 1];
    int r = lnamei(ancien, &ip);
    if (r) return r;
    if (S_ISDIR(ip->mode)) return -EPERM;
    if ((r = nouveau_nom(neuf, &d, nom))) return r;
    if (d->disque != ip->disque) return -EXDEV;
    return dir_ajoute(d, nom, ip);
}
/* droit de retirer ip du repertoire d (bit collant inclus) */
static int retirable(struct inode *d, struct inode *ip)
{
    int r = permission(d, W_OK | X_OK);
    if (r) return r;
    if ((d->mode & S_ISVTX) && cur->euid && cur->euid != ip->uid && cur->euid != d->uid) return -EPERM;
    return 0;
}
static int cible(const char *p, struct inode **d, struct inode **ip, char *nom)
{
    int r = nameiparent(p, d, nom);
    if (r) return r == -EEXIST ? -EBUSY : r;
    if (!strcmp(nom, ".") || !strcmp(nom, "..")) return -EINVAL;
    if (dir_cherche(*d, nom, ip)) return -ENOENT;
    if (*ip == point_montage && racine_disque) return -EBUSY;
    return retirable(*d, *ip);
}
int fs_unlink(const char *p)
{
    struct inode *d, *ip; char nom[NAME_MAX + 1];
    int r = cible(p, &d, &ip, nom);
    if (r) return r;
    if (S_ISDIR(ip->mode)) return -EPERM;
    dir_retire(d, nom); ilibere(ip);
    return 0;
}
static void retire_dir(struct inode *d, const char *nom, struct inode *ip)
{
    dir_retire(ip, ".");
    dir_retire(ip, "..");            /* d perd un lien */
    dir_retire(d, nom);
    ilibere(ip);
}
int fs_rmdir(const char *p)
{
    struct inode *d, *ip; char nom[NAME_MAX + 1];
    int r = cible(p, &d, &ip, nom);
    if (r) return r;
    if (!S_ISDIR(ip->mode)) return -ENOTDIR;
    if (!dir_vide(ip)) return -ENOTEMPTY;
    retire_dir(d, nom, ip);
    return 0;
}
int fs_rename(const char *ancien, const char *neuf)
{
    struct inode *sd, *ip, *dd, *vieux = NULL; char sn[NAME_MAX + 1], dn[NAME_MAX + 1];
    int r = cible(ancien, &sd, &ip, sn);
    if (r) return r;
    if ((r = nameiparent(neuf, &dd, dn))) return r == -EEXIST ? -EBUSY : r;
    if (!strcmp(dn, ".") || !strcmp(dn, "..")) return -EINVAL;
    if (!dd->nlink) return -ENOENT;
    if (dd->disque != ip->disque) return -EXDEV;
    if ((r = permission(dd, W_OK | X_OK))) return r;
    if (S_ISDIR(ip->mode))                   /* pas de repertoire deplace dans lui-meme */
        for (struct inode *a = dd;; ) {
            if (a == ip) return -EINVAL;
            if (a == racine || a == racine_disque || dir_cherche(a, "..", &a)) break;
        }
    if (!dir_cherche(dd, dn, &vieux)) {
        if (vieux == ip) return 0;
        if ((r = retirable(dd, vieux))) return r;
        if (S_ISDIR(ip->mode)) {
            if (!S_ISDIR(vieux->mode)) return -ENOTDIR;
            if (!dir_vide(vieux)) return -ENOTEMPTY;
            retire_dir(dd, dn, vieux);
        } else {
            if (S_ISDIR(vieux->mode)) return -EISDIR;
            dir_retire(dd, dn); ilibere(vieux);
        }
    }
    if ((r = dir_ajoute(dd, dn, ip))) return r;
    dir_retire(sd, sn);
    if (S_ISDIR(ip->mode) && sd != dd) { dir_retire(ip, ".."); dir_ajoute(ip, "..", dd); }
    return 0;
}
int fs_getcwd(struct inode *d, char *buf, u64 n)
{
    char t[PATH_MAX]; u64 debut = sizeof t - 1; t[debut] = 0;
    while (d != racine) {
        struct inode *p; struct entree e; int vu = 0;
        if (racine_disque && d == racine_disque) d = point_montage;      /* son nom est celui du point de montage */
        if (dir_cherche(d, "..", &p)) return -ENOENT;
        for (u64 o = 0; o < p->size && !vu; o += sizeof e) {
            inode_lit(p, &e, o, sizeof e);
            vu = e.ino == d->ino && strcmp(e.nom, ".") && strcmp(e.nom, "..");
        }
        if (!vu) return -ENOENT;
        u64 l = strlen(e.nom);
        if (l + 1 > debut) return -ENAMETOOLONG;
        debut -= l; memcpy(t + debut, e.nom, l); t[--debut] = '/';
        d = p;
    }
    if (debut == sizeof t - 1) t[--debut] = '/';
    if (sizeof t - debut > n) return -ERANGE;
    memcpy(buf, t + debut, sizeof t - debut);
    return (int)(sizeof t - debut);
}
void fs_init(void)
{
    racine = ialloc(S_IFDIR | 0755, 0);
    dir_ajoute(racine, ".", racine); dir_ajoute(racine, "..", racine);
    iget(racine);
}
void fs_monte_disque(void)
{
    if (fs_mkdir("/disque", 0755) || namei("/disque", &point_montage)) return;
    racine_disque = disque_monte();
    if (racine_disque) iget(racine_disque), iget(point_montage);
}
