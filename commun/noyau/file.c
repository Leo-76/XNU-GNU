/* Descripteurs, fichiers ouverts, tubes et FIFO */
#include "k.h"
static struct file fichiers[NFILE];
static struct pipe pipes[NFILE / 2];

u32 nb_fichiers(void) { u32 n = 0; for (int i = 0; i < NFILE; i++) n += fichiers[i].refs > 0; return n; }
static struct file *file_alloue(void)
{
    for (int i = 0; i < NFILE; i++) if (!fichiers[i].refs) { memset(&fichiers[i], 0, sizeof *fichiers); fichiers[i].refs = 1; return &fichiers[i]; }
    return NULL;
}
static struct pipe *pipe_alloue(void)
{
    for (int i = 0; i < NFILE / 2; i++) if (!pipes[i].utilise) {
        struct pipe *p = &pipes[i];
        memset(p, 0, sizeof *p);
        if (!(p->buf = page_alloc())) return NULL;
        p->utilise = 1;
        return p;
    }
    return NULL;
}
static void pipe_libere(struct pipe *p) { page_free(p->buf); p->utilise = 0; }

struct file *fd_get(int fd) { return fd < 0 || fd >= OPEN_MAX ? NULL : cur->fd[fd]; }
static int fd_libre(int min) { for (int i = min; i < OPEN_MAX; i++) if (!cur->fd[i]) return i; return -EMFILE; }
static int lisible(struct file *f) { return (f->flags & O_ACCMODE) != O_WRONLY; }
static int ecrivable(struct file *f) { return (f->flags & O_ACCMODE) != O_RDONLY; }

static void file_lache(struct file *f);
void file_ferme(struct file *f)
{
    /* POSIX : fermer un descripteur rend tous les verrous du processus sur ce fichier */
    if (f->ip && cur) verrous_libere(f->ip, cur->pid);
    file_lache(f);
}
/* rend une reference ; la derniere ferme vraiment */
static void file_lache(struct file *f)
{
    if (--f->refs) return;
    struct pipe *p = f->pipe;
    if (p) {
        if (lisible(f)) p->lecteurs--;
        if (ecrivable(f)) p->ecrivains--;
        reveiller(p);
        if (!p->lecteurs && !p->ecrivains) { if (f->ip) f->ip->pipe = NULL; pipe_libere(p); }
    }
    if (f->ip) iput(f->ip);
}

/* ouverture d'une FIFO : bloque jusqu'a la presence de l'autre extremite */
static int fifo_ouvre(struct file *f, struct inode *ip)
{
    if (!ip->pipe && !(ip->pipe = pipe_alloue())) return -ENFILE;
    struct pipe *p = f->pipe = ip->pipe;
    int mode = f->flags & O_ACCMODE;
    if (mode != O_WRONLY) p->lecteurs++, p->ouv_l++;
    if (mode != O_RDONLY) p->ecrivains++, p->ouv_e++;
    reveiller(p);
    if (mode == O_RDWR) return 0;
    if (f->flags & O_NONBLOCK) return mode == O_WRONLY && !p->lecteurs ? -ENXIO : 0;
    u32 vu = mode == O_RDONLY ? p->ouv_e : p->ouv_l;
    while (!(mode == O_RDONLY ? p->ecrivains : p->lecteurs) && vu == (mode == O_RDONLY ? p->ouv_e : p->ouv_l))
        if (dormir(p)) return -ERESTART;
    return 0;
}

long sys_open(const char *chemin, int flags, u32 mode)
{
    struct inode *ip; int r, cree = 0;
    int fd = fd_libre(0);
    if (fd < 0) return fd;
    char but[PATH_MAX];
    if (flags & (O_NOFOLLOW | O_EXCL)) {
        r = lnamei(chemin, &ip);
        if (!r && S_ISLNK(ip->mode) && !(flags & O_CREAT)) return -ELOOP;
        if (!r && S_ISLNK(ip->mode) && !(flags & O_EXCL)) return -ELOOP;
    } else {
        if ((flags & O_CREAT) && (r = fs_suit_final(chemin, but))) return r;
        if (flags & O_CREAT) chemin = but;
        r = namei(chemin, &ip);
    }
    if (r == -ENOENT && (flags & O_CREAT)) {
        if ((r = fs_cree(chemin, S_IFREG | (mode & 07777 & ~cur->umask), 0, &ip))) return r;
        cree = 1;
    } else if (r) return r;
    else if ((flags & O_CREAT) && (flags & O_EXCL)) return -EEXIST;
    int acc = flags & O_ACCMODE;
    if (S_ISDIR(ip->mode) && (acc != O_RDONLY || (flags & O_CREAT))) return -EISDIR;
    if ((flags & O_DIRECTORY) && !S_ISDIR(ip->mode)) return -ENOTDIR;
    if (!cree && (r = permission(ip, acc == O_RDONLY ? R_OK : acc == O_WRONLY ? W_OK : R_OK | W_OK))) return r;
    struct file *f = file_alloue();
    if (!f) return -ENFILE;
    f->flags = flags; f->ip = iget(ip);
    if (S_ISFIFO(ip->mode)) {
        if ((r = fifo_ouvre(f, ip))) { file_ferme(f); return r; }
    } else if ((flags & O_TRUNC) && S_ISREG(ip->mode) && acc != O_RDONLY) inode_tronque(ip, 0);
    cur->fd[fd] = f;
    if (flags & O_CLOEXEC) cur->cloexec |= 1u << fd; else cur->cloexec &= ~(1u << fd);
    return fd;
}
long sys_close(int fd)
{
    struct file *f = fd_get(fd);
    if (!f) return -EBADF;
    cur->fd[fd] = NULL; cur->cloexec &= ~(1u << fd);
    file_ferme(f);
    return 0;
}

static long pipe_lit(struct file *f, u64 ubuf, u64 n)
{
    struct pipe *p = f->pipe;
    while (p->lu == p->ecrit) {
        if (!p->ecrivains || !n) return 0;
        if (f->flags & O_NONBLOCK) return -EAGAIN;
        if (dormir(p)) return -ERESTART;
    }
    u64 i = 0;
    for (; i < n && p->lu != p->ecrit; i++) ((char *)ubuf)[i] = p->buf[p->lu++ % PIPE_BUF];
    reveiller(p);
    return (long)i;
}
static long pipe_ecrit(struct file *f, u64 ubuf, u64 n)
{
    struct pipe *p = f->pipe;
    u64 i = 0;
    while (i < n) {
        if (!p->lecteurs) { signal_envoie(cur, SIGPIPE); return -EPIPE; }
        u32 place = PIPE_BUF - (p->ecrit - p->lu);
        /* une ecriture d'au plus PIPE_BUF octets est atomique */
        if (!place || (n <= PIPE_BUF && place < n)) {
            if (f->flags & O_NONBLOCK) return i ? (long)i : -EAGAIN;
            if (dormir(p)) return i ? (long)i : -ERESTART;
            continue;
        }
        while (i < n && p->ecrit - p->lu < PIPE_BUF) p->buf[p->ecrit++ % PIPE_BUF] = ((char *)ubuf)[i++];
        reveiller(p);
    }
    return (long)i;
}

static long read_fichier(struct file *f, u64 buf, u64 n);
long sys_read(int fd, u64 buf, u64 n)
{
    struct file *f = fd_get(fd);
    if (!f || !lisible(f)) return -EBADF;
    f->refs++; moi->tenu = f;
    long r = read_fichier(f, buf, n);
    moi->tenu = NULL; file_lache(f);
    return r;
}
static long read_fichier(struct file *f, u64 buf, u64 n)
{
    if (!user_ok(buf, n, 1)) return -EFAULT;
    if (f->pipe) return pipe_lit(f, buf, n);
    struct inode *ip = f->ip;
    if (S_ISCHR(ip->mode)) return ip->rdev == 1 ? tty_lit(buf, n, f->flags & O_NONBLOCK) : ip->rdev == 3 ? (memset((void *)buf, 0, n), (long)n) : 0;
    if (S_ISDIR(ip->mode)) return -EISDIR;
    long r = inode_lit(ip, (void *)buf, f->off, n);
    f->off += r; ip->atime = maintenant();
    return r;
}
static long write_fichier(struct file *f, u64 buf, u64 n);
long sys_write(int fd, u64 buf, u64 n)
{
    struct file *f = fd_get(fd);
    if (!f || !ecrivable(f)) return -EBADF;
    f->refs++; moi->tenu = f;
    long r = write_fichier(f, buf, n);
    moi->tenu = NULL; file_lache(f);
    return r;
}
static long write_fichier(struct file *f, u64 buf, u64 n)
{
    if (!user_ok(buf, n, 0)) return -EFAULT;
    if (f->pipe) return pipe_ecrit(f, buf, n);
    struct inode *ip = f->ip;
    if (S_ISCHR(ip->mode)) return ip->rdev == 1 ? tty_ecrit(buf, n) : (long)n;
    if (f->flags & O_APPEND) f->off = ip->size;
    if (n && S_ISREG(ip->mode)) {           /* RLIMIT_FSIZE : ecriture partielle, puis SIGXFSZ */
        if (f->off >= cur->lim_fichier) { signal_envoie(cur, SIGXFSZ); return -EFBIG; }
        if (n > cur->lim_fichier - f->off) n = cur->lim_fichier - f->off;
    }
    long r = inode_ecrit(ip, (void *)buf, f->off, n);
    if (r > 0) f->off += r;
    return r;
}
long sys_lseek(int fd, long d, int d_ou)
{
    struct file *f = fd_get(fd);
    if (!f) return -EBADF;
    if (f->pipe || S_ISCHR(f->ip->mode)) return -ESPIPE;
    long base = d_ou == SEEK_SET ? 0 : d_ou == SEEK_CUR ? (long)f->off : d_ou == SEEK_END ? (long)f->ip->size : -1;
    if (base < 0 || base + d < 0) return -EINVAL;
    f->off = base + d;
    return (long)f->off;
}
static long dup_depuis(int fd, int min)
{
    struct file *f = fd_get(fd);
    if (!f) return -EBADF;
    if (min < 0 || min >= OPEN_MAX) return -EINVAL;
    int n = fd_libre(min);
    if (n >= 0) { cur->fd[n] = f; f->refs++; cur->cloexec &= ~(1u << n); }
    return n;
}
long sys_dup(int fd) { return dup_depuis(fd, 0); }
long sys_dup2(int a, int b)
{
    struct file *f = fd_get(a);
    if (!f || b < 0 || b >= OPEN_MAX) return -EBADF;
    if (a == b) return b;
    if (cur->fd[b]) sys_close(b);
    cur->fd[b] = f; f->refs++; cur->cloexec &= ~(1u << b);
    return b;
}
long sys_pipe(struct cadre *c, u64 ufd)
{
    if (!abi_tube_valide(ufd)) return -EFAULT;
    int a = fd_libre(0), b = a < 0 ? a : fd_libre(a + 1);
    if (b < 0) return b;
    struct pipe *p = pipe_alloue();
    struct file *l = file_alloue(), *e = l ? file_alloue() : NULL;
    if (!p || !e) { if (p) pipe_libere(p); if (l) l->refs = 0; return -ENFILE; }
    l->pipe = e->pipe = p; l->flags = O_RDONLY; e->flags = O_WRONLY;
    p->lecteurs = p->ecrivains = 1;
    cur->fd[a] = l; cur->fd[b] = e; cur->cloexec &= ~((1u << a) | (1u << b));
    return abi_tube(c, ufd, a, b);
}
long sys_fcntl(int fd, int cmd, long arg)
{
    struct file *f = fd_get(fd);
    if (!f) return -EBADF;
    switch (cmd) {
    case F_GETLK: case F_SETLK: case F_SETLKW: return verrou_fcntl(f, cmd, (u64)arg);
    case F_DUPFD: return dup_depuis(fd, (int)arg);
    case F_GETFD: return (cur->cloexec >> fd) & 1;
    case F_SETFD: if (arg & FD_CLOEXEC) cur->cloexec |= 1u << fd; else cur->cloexec &= ~(1u << fd); return 0;
    case F_GETFL: return f->flags & (O_ACCMODE | O_APPEND | O_NONBLOCK);
    case F_SETFL: f->flags = (f->flags & ~(O_APPEND | O_NONBLOCK)) | (arg & (O_APPEND | O_NONBLOCK)); return 0;
    }
    return -EINVAL;
}
