/* Aiguillage des appels systeme : « syscall », numero dans rax, arguments rdi rsi rdx r10 */
#include "k.h"
#include "nom.h"

static int chemin(u64 u, char *k)
{
    int r = copyinstr(k, u, PATH_MAX);
    if (cur->at_n < 2) cur->at_chemin[cur->at_n++] = k;     /* pour les appels *at : voir resout */
    return r < 0 ? r : 0;
}
#define CHEMIN(k, u) char k[PATH_MAX]; if ((r = chemin(u, k))) return r

static long remplit_stat(struct inode *ip, struct file *f, u64 u)
{
    struct stat s;
    memset(&s, 0, sizeof s);
    if (!ip) { s.st_mode = S_IFIFO | 0600; s.st_size = f->pipe->ecrit - f->pipe->lu; }
    else {
        s.st_dev = 1 + ip->disque; s.st_ino = ip->ino; s.st_mode = ip->mode; s.st_nlink = ip->nlink; s.st_uid = ip->uid;
        s.st_gid = ip->gid; s.st_rdev = ip->rdev; s.st_size = ip->size;
        s.st_atime = ip->atime; s.st_mtime = ip->mtime; s.st_ctime = ip->ctime;
    }
    return copyout(u, &s, sizeof s);
}
static long proprietaire(struct inode *ip) { return cur->euid == 0 || cur->euid == ip->uid ? 0 : -EPERM; }

/* getpriority rend nice + NZERO (toujours positif) ; who = 0 designe l'appelant */
static long priorite(int genre, int qui, int pose, int valeur)
{
    if (genre < PRIO_PROCESS || genre > PRIO_USER) return -EINVAL;
    if (!qui) qui = genre == PRIO_PROCESS ? cur->pid : genre == PRIO_PGRP ? cur->pgid : (int)cur->uid;
    if (valeur < -NZERO) valeur = -NZERO;
    if (valeur > NZERO - 1) valeur = NZERO - 1;
    int trouves = 0, mini = NZERO; long r = 0;
    for (int i = 0; i < NPROC; i++) {
        struct proc *p = &procs[i];
        if (p->etat == LIBRE || (genre == PRIO_PROCESS ? p->pid : genre == PRIO_PGRP ? p->pgid : (int)p->uid) != qui) continue;
        trouves++;
        if (!pose) { if (p->nice < mini) mini = p->nice; continue; }
        if (cur->euid && cur->euid != p->uid && cur->euid != p->euid) { r = -EPERM; continue; }
        if (cur->euid && valeur < p->nice) { r = -EACCES; continue; }
        p->nice = valeur;
    }
    if (!trouves) return -ESRCH;
    return pose ? r : mini + NZERO;
}
static long systeme_etat(struct inode *ip, u64 u)
{
    struct statvfs s;
    memset(&s, 0, sizeof s);
    s.f_bsize = s.f_frsize = PAGE; s.f_namemax = NAME_MAX; s.f_fsid = 1 + ip->disque;
    if (ip->disque) disque_etat(&s.f_blocks, &s.f_bfree, &s.f_files, &s.f_ffree);
    else {                      /* systeme en memoire : il partage la memoire libre avec les programmes */
        s.f_blocks = pages_totales(); s.f_bfree = pages_libres(); s.f_files = NRAM;
        for (int i = 0; i < NRAM; i++) s.f_ffree += !inode_numero(i + 1)->utilise;
    }
    s.f_bavail = s.f_bfree; s.f_favail = s.f_ffree;
    return copyout(u, &s, sizeof s);
}
/* un utilisateur ordinaire ne voit que ses processus */
static long liste_fichiers(u64 u, u64 max)
{
    u64 n = 0;
    for (int i = 0; i < NPROC; i++) {
        struct proc *p = &procs[i];
        if (p->etat == LIBRE || p->etat == ZOMBIE || (cur->euid && p->uid != cur->uid)) continue;
        for (int k = -1; k < OPEN_MAX + NREGION; k++) {
            struct inode *ip = k < 0 ? p->cwd : k < OPEN_MAX ? (p->fd[k] ? p->fd[k]->ip : NULL) : p->regions[k - OPEN_MAX].ip;
            if (!ip) continue;
            struct fichinfo fi = { p->pid, p->uid, 1 + ip->disque, ip->ino, k < 0 ? 'c' : k < OPEN_MAX ? 'f' : 'm' };
            if (n < max && copyout(u + n * sizeof fi, &fi, sizeof fi)) return -EFAULT;
            n++;
        }
    }
    return (long)n;
}

static long appel(struct cadre *c);
/* point de depart d'un chemin relatif : le repertoire ouvert en dfd (NULL : repertoire courant) */
static long depart_de(u64 dfd, u64 uchemin, struct inode **base)
{
    char premier;
    *base = NULL;
    if ((int)dfd == AT_FDCWD) return 0;
    if (copyin(&premier, uchemin, 1)) return -EFAULT;
    if (premier == '/' || !premier) return 0;
    struct file *f = fd_get((int)dfd);
    if (!f) return -EBADF;
    if (!f->ip || !S_ISDIR(f->ip->mode)) return -ENOTDIR;
    *base = f->ip;
    return 0;
}
static long changes_de_temps(struct cadre *c)
{
    struct inode *ip; long r;
    struct timespec t[2] = { { 0, UTIME_NOW }, { 0, UTIME_NOW } };
    if (c->rdx && copyin(t, c->rdx, sizeof t)) return -EFAULT;
    for (int k = 0; k < 2; k++)
        if (t[k].tv_nsec != UTIME_NOW && t[k].tv_nsec != UTIME_OMIT && (t[k].tv_nsec < 0 || t[k].tv_nsec >= 1000000000)) return -EINVAL;
    if (!c->rsi) {                          /* futimens : le fichier ouvert */
        struct file *f = fd_get((int)c->rdi);
        if (!f) return -EBADF;
        if (!(ip = f->ip)) return -EINVAL;
    } else {
        CHEMIN(p, c->rsi);
        if ((r = c->r10 & AT_SYMLINK_NOFOLLOW ? lnamei(p, &ip) : namei(p, &ip))) return r;
    }
    if (t[0].tv_nsec == UTIME_OMIT && t[1].tv_nsec == UTIME_OMIT) return 0;
    if (t[0].tv_nsec == UTIME_NOW && t[1].tv_nsec == UTIME_NOW) { if (proprietaire(ip) && (r = permission(ip, W_OK))) return r; }
    else if ((r = proprietaire(ip))) return r;
    /* les dates des fichiers sont en secondes entieres */
    if (t[0].tv_nsec != UTIME_OMIT) ip->atime = t[0].tv_nsec == UTIME_NOW ? maintenant() : t[0].tv_sec;
    if (t[1].tv_nsec != UTIME_OMIT) ip->mtime = t[1].tv_nsec == UTIME_NOW ? maintenant() : t[1].tv_sec;
    ip->ctime = maintenant();
    disque_inode(ip);
    return 0;
}
static long appel_at_corps(struct cadre *c)
{
    struct cadre d = *c; long r; struct inode *ip;
    u64 a = c->rdi, b = c->rsi, e = c->rdx, f = c->r10, g = c->r8;
    /* le chemin relatif au repertoire courant : l'appel ordinaire fait le reste */
#define ORDINAIRE(numero, x, y, z) (d.rax = (numero), d.rdi = (x), d.rsi = (y), d.rdx = (z), appel(&d))
#define DEPART(k, dfd, chem) do { if ((r = depart_de(dfd, chem, &cur->at_base[k]))) return r; } while (0)
    switch (c->rax) {
    case SYS_openat: DEPART(0, a, b); return ORDINAIRE(SYS_open, b, e, f);
    case SYS_mkdirat: DEPART(0, a, b); return ORDINAIRE(SYS_mkdir, b, e, 0);
    case SYS_mknodat: DEPART(0, a, b); return ORDINAIRE(SYS_mknod, b, e, f);
    case SYS_fstatat:
        if (f & ~(u64)AT_SYMLINK_NOFOLLOW) return -EINVAL;
        DEPART(0, a, b); return ORDINAIRE(f ? SYS_lstat : SYS_stat, b, e, 0);
    case SYS_unlinkat:
        if (e & ~(u64)AT_REMOVEDIR) return -EINVAL;
        DEPART(0, a, b); return ORDINAIRE(e ? SYS_rmdir : SYS_unlink, b, 0, 0);
    case SYS_readlinkat: DEPART(0, a, b); return ORDINAIRE(SYS_readlink, b, e, f);
    case SYS_symlinkat: {
        DEPART(0, b, e);
        CHEMIN(cible_, a);                  /* le contenu du lien n'est pas resolu : */
        cur->at_n = 0;                      /* la premiere base vaut pour le chemin qui suit */
        CHEMIN(p, e);
        return fs_symlink(cible_, p);
    }
    case SYS_renameat: DEPART(0, a, b); DEPART(1, e, f); return ORDINAIRE(SYS_rename, b, f, 0);
    case SYS_linkat: {
        if (g & ~(u64)AT_SYMLINK_FOLLOW) return -EINVAL;
        DEPART(0, a, b); DEPART(1, e, f);
        CHEMIN(p, b); CHEMIN(q, f);
        char suivi[PATH_MAX];
        if (g && (r = fs_suit_final(p, suivi))) return r;
        return fs_link(g ? suivi : p, q);
    }
    case SYS_fchownat:
        if (g & ~(u64)AT_SYMLINK_NOFOLLOW) return -EINVAL;
        DEPART(0, a, b); return ORDINAIRE(g ? SYS_lchown : SYS_chown, b, e, f);
    case SYS_fchmodat: {
        if (f & ~(u64)AT_SYMLINK_NOFOLLOW) return -EINVAL;
        DEPART(0, a, b);
        if (f) {
            CHEMIN(p, b);
            if ((r = lnamei(p, &ip))) return r;
            if (S_ISLNK(ip->mode)) return -ENOTSUP;
            cur->at_n = 0;
        }
        return ORDINAIRE(SYS_chmod, b, e, 0);
    }
    case SYS_faccessat:
        if (f & ~(u64)AT_EACCESS) return -EINVAL;
        DEPART(0, a, b);
        if (!f) return ORDINAIRE(SYS_access, b, e, 0);
        {
            CHEMIN(p, b);
            if (e & ~7ull) return -EINVAL;
            if ((r = namei(p, &ip))) return r;
            return e ? permission(ip, (int)e) : 0;
        }
    case SYS_utimensat: if (b) DEPART(0, a, b); return changes_de_temps(c);
    }
    return -ENOSYS;
#undef ORDINAIRE
#undef DEPART
}
static long appel_at(struct cadre *c)
{
    cur->at_base[0] = cur->at_base[1] = NULL; cur->at_chemin[0] = cur->at_chemin[1] = NULL; cur->at_n = 0;
    long r = appel_at_corps(c);
    cur->at_base[0] = cur->at_base[1] = NULL; cur->at_chemin[0] = cur->at_chemin[1] = NULL;
    return r;
}

static long appel(struct cadre *c)
{
    u64 a = c->rdi, b = c->rsi, d = c->rdx;
    struct inode *ip; struct file *f; long r;
    switch (c->rax) {
    case SYS_openat: case SYS_mkdirat: case SYS_mknodat: case SYS_fchownat: case SYS_fstatat: case SYS_unlinkat: case SYS_renameat:
    case SYS_linkat: case SYS_symlinkat: case SYS_readlinkat: case SYS_fchmodat: case SYS_faccessat: case SYS_utimensat:
        return appel_at(c);
    case SYS_fchdir: {
        if (!(f = fd_get((int)a))) return -EBADF;
        if (!(ip = f->ip) || !S_ISDIR(ip->mode)) return -ENOTDIR;
        if ((r = permission(ip, X_OK))) return r;
        iget(ip); iput(cur->cwd); cur->cwd = ip;
        return 0;
    }
    case SYS_read: return sys_read((int)a, b, d);
    case SYS_write: return sys_write((int)a, b, d);
    case SYS_open: { CHEMIN(p, a); return sys_open(p, (int)b, (u32)d); }
    case SYS_close: return sys_close((int)a);
    case SYS_stat: { CHEMIN(p, a); if ((r = namei(p, &ip))) return r; return remplit_stat(ip, NULL, b); }
    case SYS_lstat: { CHEMIN(p, a); if ((r = lnamei(p, &ip))) return r; return remplit_stat(ip, NULL, b); }
    case SYS_symlink: { CHEMIN(q, a); CHEMIN(p, b); return fs_symlink(q, p); }
    case SYS_readlink: {
        CHEMIN(p, a);
        if ((r = lnamei(p, &ip))) return r;
        if (!S_ISLNK(ip->mode) || !(long)d) return -EINVAL;
        u64 n = ip->size < d ? ip->size : d;
        if (!user_ok(b, n, 1)) return -EFAULT;
        inode_lit(ip, (void *)b, 0, n);
        return (long)n;
    }
    case SYS_fstat: if (!(f = fd_get((int)a))) return -EBADF; return remplit_stat(f->ip, f, b);
    case SYS_lseek: return sys_lseek((int)a, (long)b, (int)d);
    case SYS_pread: case SYS_pwrite: {      /* a la position r10, sans deplacer celle du fichier */
        if (!(f = fd_get((int)a))) return -EBADF;
        if (!f->ip || !S_ISREG(f->ip->mode)) return -ESPIPE;
        if ((long)c->r10 < 0) return -EINVAL;
        u64 avant = f->off; int fl = f->flags;
        f->off = c->r10; f->flags &= ~O_APPEND;
        r = c->rax == SYS_pread ? sys_read((int)a, b, d) : sys_write((int)a, b, d);
        f->off = avant; f->flags = fl;
        return r;
    }
    case SYS_brk: {
        if (a < cur->brk_debut || a > cur->brk_debut + 0x4000000) return (long)cur->brk;
        for (u64 v = (cur->brk + PAGE - 1) & ~(PAGE - 1); v < a; v += PAGE)
            if (vm_map(cur->pml4, v, 1)) return (long)cur->brk;
        cur->brk = a;               /* les pages liberees restent projetees jusqu'a exec ou exit */
        return (long)a;
    }
    case SYS_sigaction: {
        int s = (int)a; struct sigaction n;
        if (s < 1 || s >= NSIG) return -EINVAL;
        if (b) {
            if (s == SIGKILL || s == SIGSTOP) return -EINVAL;
            if (copyin(&n, b, sizeof n)) return -EFAULT;
        }
        if (d && copyout(d, &cur->act[s], sizeof n)) return -EFAULT;
        if (b) {
            cur->act[s] = n;
            if (n.sa_handler == SIG_IGN || (n.sa_handler == SIG_DFL && (s == SIGCHLD || s == SIGCONT))) signal_purge(cur, s);
        }
        return 0;
    }
    case SYS_sigprocmask: {
        u64 set = 0, old = moi->bloques;
        if (b && copyin(&set, b, 8)) return -EFAULT;
        if (d && copyout(d, &old, 8)) return -EFAULT;
        if (b) {
            if (a == SIG_BLOCK) moi->bloques |= set;
            else if (a == SIG_UNBLOCK) moi->bloques &= ~set;
            else if (a == SIG_SETMASK) moi->bloques = set;
            else return -EINVAL;
            moi->bloques &= ~(BIT(SIGKILL) | BIT(SIGSTOP));
        }
        return 0;
    }
    case SYS_sigpending: { u64 s = (moi->pending | cur->pending) & moi->bloques; return copyout(a, &s, 8); }
    case SYS_sigsuspend: {
        u64 m;
        if (copyin(&m, a, 8)) return -EFAULT;
        moi->masque_sauve = moi->bloques; moi->a_masque_sauve = 1;
        moi->bloques = m & ~(BIT(SIGKILL) | BIT(SIGSTOP));
        while (!dormir(&moi->pending)) { }
        return -EINTR;
    }
    case SYS_pause: while (!dormir(&moi->pending)) { } return -EINTR;
    case SYS_ioctl:
        if (!(f = fd_get((int)a))) return -EBADF;
        if (!f->ip || !S_ISCHR(f->ip->mode) || f->ip->rdev != 1) return -ENOTTY;
        return tty_ioctl((int)b, d);
    case SYS_access: {
        CHEMIN(p, a);
        /* access utilise l'identite reelle */
        u32 eu = cur->euid, eg = cur->egid;
        cur->euid = cur->uid; cur->egid = cur->gid;
        r = namei(p, &ip);
        if (!r && b) r = permission(ip, (int)b);
        cur->euid = eu; cur->egid = eg;
        return r;
    }
    case SYS_pipe: return sys_pipe(c, a);
    case SYS_dup: return sys_dup((int)a);
    case SYS_dup2: return sys_dup2((int)a, (int)b);
    case SYS_fcntl: return sys_fcntl((int)a, (int)b, (long)d);
    case SYS_nanosleep: {
        struct timespec t;
        if (copyin(&t, a, sizeof t)) return -EFAULT;
        if (t.tv_sec < 0 || t.tv_nsec < 0 || t.tv_nsec >= 1000000000) return -EINVAL;
        if (d == 1) {                                  /* echeance absolue en temps reel */
            long but = t.tv_sec * HZ + (t.tv_nsec + 1000000000 / HZ - 1) / (1000000000 / HZ);
            while ((long)(heure_boot * HZ + heure_frac + tics) < but) {
                moi->reveil = tics + 1;                /* un tic a la fois : l'heure peut changer */
                int i = dormir(&moi->reveil);
                moi->reveil = 0;
                if (i) return -ERESTART_NOHAND;
            }
            return 0;
        }
        u64 fin = moi->sommeil ? moi->sommeil : tics + t.tv_sec * HZ + (t.tv_nsec + 1000000000 / HZ - 1) / (1000000000 / HZ);
        moi->sommeil = 0;
        while (tics < fin) {
            moi->reveil = fin;
            int i = dormir(&moi->reveil);
            moi->reveil = 0;
            if (i) {                                   /* signal : indique le temps restant */
                if (b) { u64 q = fin > tics ? fin - tics : 0; t.tv_sec = q / HZ; t.tv_nsec = (q % HZ) * (1000000000 / HZ); copyout(b, &t, sizeof t); }
                moi->sommeil = fin;
                return -ERESTART_NOHAND;
            }
        }
        return 0;
    }
    case SYS_alarm: {
        long reste = cur->alarme > tics ? (long)((cur->alarme - tics + HZ - 1) / HZ) : 0;
        cur->alarme = a ? tics + a * HZ : 0;
        return reste;
    }
    case SYS_getpid: return cur->pid;
    case SYS_getppid: return cur->ppid;
    case SYS_fork: return sys_fork();
    case SYS_execve: { CHEMIN(p, a); return sys_execve(p, b, d); }
    case SYS_exit: proc_exit((int)(a & 255) << 8);
    case SYS_wait4: return sys_wait4((int)a, b, (int)d);
    case SYS_kill: return sys_kill((int)a, (int)b);
    case SYS_uname: {
        struct utsname u = { SYSTEME, "noyau", "1.0", VERSION_COTE, "x86_64" };
        return copyout(a, &u, sizeof u);
    }
    case SYS_ftruncate:
        if (!(f = fd_get((int)a))) return -EBADF;
        if (!f->ip || !S_ISREG(f->ip->mode) || (f->flags & O_ACCMODE) == O_RDONLY || (long)b < 0) return -EINVAL;
        if (b > TAILLE_MAX) return -EFBIG;
        if (b > f->ip->size && b > cur->lim_fichier) { signal_envoie(cur, SIGXFSZ); return -EFBIG; }
        inode_tronque(f->ip, b); return 0;
    case SYS_getcwd: {
        char p[PATH_MAX];
        r = fs_getcwd(cur->cwd, p, b < PATH_MAX ? b : PATH_MAX);
        if (r < 0) return r;
        return copyout(a, p, r) ? -EFAULT : r;
    }
    case SYS_chdir: {
        CHEMIN(p, a);
        if ((r = namei(p, &ip))) return r;
        if (!S_ISDIR(ip->mode)) return -ENOTDIR;
        if ((r = permission(ip, X_OK))) return r;
        iget(ip); iput(cur->cwd); cur->cwd = ip;
        return 0;
    }
    case SYS_rename: { CHEMIN(p, a); CHEMIN(q, b); return fs_rename(p, q); }
    case SYS_link: { CHEMIN(p, a); CHEMIN(q, b); return fs_link(p, q); }
    case SYS_mkdir: { CHEMIN(p, a); return fs_mkdir(p, b & 07777 & ~cur->umask); }
    case SYS_rmdir: { CHEMIN(p, a); return fs_rmdir(p); }
    case SYS_unlink: { CHEMIN(p, a); return fs_unlink(p); }
    case SYS_mknod: {
        CHEMIN(p, a);
        if (!S_ISFIFO(b) && !S_ISREG(b) && !S_ISCHR(b)) return -EINVAL;
        if (S_ISCHR(b) && cur->euid) return -EPERM;
        return fs_cree(p, (u32)b & ~cur->umask, (u32)d, NULL);
    }
    case SYS_chmod: {
        CHEMIN(p, a);
        if ((r = namei(p, &ip)) || (r = proprietaire(ip))) return r;
        ip->mode = (ip->mode & S_IFMT) | (b & 07777); ip->ctime = maintenant();
        disque_inode(ip);
        return 0;
    }
    case SYS_fchmod: {
        struct file *g = fd_get((int)a);
        if (!g) return -EBADF;
        if (!g->ip) return -EINVAL;
        if ((r = proprietaire(g->ip))) return r;
        g->ip->mode = (g->ip->mode & S_IFMT) | (b & 07777); g->ip->ctime = maintenant();
        disque_inode(g->ip);
        return 0;
    }
    case SYS_chown: case SYS_lchown: {
        CHEMIN(p, a);
        if ((r = c->rax == SYS_chown ? namei(p, &ip) : lnamei(p, &ip))) return r;
        if (cur->euid && (cur->euid != ip->uid || ((u32)b != ~0u && (u32)b != ip->uid) || ((u32)d != ~0u && !membre((u32)d)))) return -EPERM;
        if ((u32)b != ~0u) ip->uid = (u32)b;
        if ((u32)d != ~0u) ip->gid = (u32)d;
        if (cur->euid) ip->mode &= ~(S_ISUID | S_ISGID);
        ip->ctime = maintenant();
        disque_inode(ip);
        return 0;
    }
    case SYS_utime: {
        CHEMIN(p, a);
        struct utimbuf t = { maintenant(), maintenant() };
        if ((r = namei(p, &ip))) return r;
        if (b) { if (copyin(&t, b, sizeof t)) return -EFAULT; if ((r = proprietaire(ip))) return r; }
        else if (proprietaire(ip) && (r = permission(ip, W_OK))) return r;
        ip->atime = t.actime; ip->mtime = t.modtime; ip->ctime = maintenant();
        disque_inode(ip);
        return 0;
    }
    case SYS_umask: r = cur->umask; cur->umask = a & 0777; return r;
    case SYS_gettimeofday: {
        struct timeval t = { maintenant(), ((tics + heure_frac) % HZ) * (1000000 / HZ) };
        return copyout(a, &t, sizeof t);
    }
    case SYS_select: return sys_select(a);
    case SYS_poll: return sys_poll(a, b, (i64)d);
    case SYS_mmap: return sys_mmap(a);
    case SYS_munmap: return sys_munmap(a, b);
    case SYS_mprotect: return sys_mprotect(a, b, d);
    case SYS_msync: return sys_msync(a, b, d);
    case SYS_mlock: return sys_mlock(a, b);
    case SYS_set_robust_list: case SYS_fil_cree: case SYS_fil_fin: case SYS_futex: case SYS_fil_tls: case SYS_tkill: case SYS_gettid: case SYS_fil_sched: case SYS_fil_temps:
        return fil_appel(c->rax, a, b, d);
    case SYS_sched_yield: case SYS_sigtimedwait: case SYS_sigqueue: case SYS_sigaltstack:
    case SYS_sched_setparam: case SYS_sched_getparam: case SYS_sched_setscheduler: case SYS_sched_getscheduler:
    case SYS_sched_get_priority_max: case SYS_sched_get_priority_min: case SYS_sched_rr_get_interval:
    case SYS_timer_create: case SYS_timer_settime: case SYS_timer_gettime: case SYS_timer_getoverrun: case SYS_timer_delete:
        return temps_appel(c->rax, a, b, d);
    case SYS_clock_gettime: case SYS_clock_getres: {
        if (a > 3) return -EINVAL;   /* 0 temps reel, 1 monotone, 2 processeur du processus, 3 du fil */
        struct timespec t = { 0, 1000000000 / HZ };
        if (c->rax == SYS_clock_gettime) {
            t.tv_sec = a == 0 ? maintenant() : (time_t)(tics / HZ);
            t.tv_nsec = ((a == 0 ? tics + heure_frac : tics) % HZ) * (1000000000 / HZ);
            if (a >= 2) {
                u64 n = a == 2 ? cur->utime + cur->stime + cur->decal_cpu : moi->temps + moi->decal_temps;
                t.tv_sec = n / HZ; t.tv_nsec = (n % HZ) * (1000000000 / HZ);
            }
        } else if (!b) return 0;
        return copyout(b, &t, sizeof t);
    }
    case SYS_clock_settime: {
        struct timespec t;
        if (a != 0 && a != 2 && a != 3) return -EINVAL;
        if (copyin(&t, b, sizeof t)) return -EFAULT;
        if (t.tv_sec < 0 || t.tv_nsec < 0 || t.tv_nsec >= 1000000000) return -EINVAL;
        if (a) {                       /* horloge processeur du processus ou du fil : chacun regle la sienne */
            long n = t.tv_sec * HZ + t.tv_nsec / (1000000000 / HZ);
            if (a == 2) cur->decal_cpu = n - (long)(cur->utime + cur->stime);
            else moi->decal_temps = n - (long)moi->temps;
            return 0;
        }
        if (cur->euid) return -EPERM;
        long avant = heure_boot * HZ + heure_frac;
        long apres = t.tv_sec * HZ + t.tv_nsec / (1000000000 / HZ) - (long)tics;
        heure_boot = apres / HZ; heure_frac = apres % HZ;
        temps_horloge_change(apres - avant);
        return 0;
    }
    case SYS_times: {
        struct tms t = { cur->utime, cur->stime, cur->cutime, cur->cstime };
        if (a && copyout(a, &t, sizeof t)) return -EFAULT;
        return (long)tics;
    }
    case SYS_getuid: return cur->uid;
    case SYS_geteuid: return cur->euid;
    case SYS_getgid: return cur->gid;
    case SYS_getegid: return cur->egid;
    case SYS_getgroups:
        if (!a) return cur->ngroupes;
        if ((int)a < cur->ngroupes) return -EINVAL;
        if (cur->ngroupes && copyout(b, cur->groupes, cur->ngroupes * 4)) return -EFAULT;
        return cur->ngroupes;
    case SYS_setgroups:
        if (cur->euid) return -EPERM;
        if (a > NGROUPS_MAX) return -EINVAL;
        if (a && copyin(cur->groupes, b, a * 4)) return -EFAULT;
        cur->ngroupes = (int)a;
        return 0;
    case SYS_setreuid_effectif: {           /* seteuid (b = 0) et setegid (b = 1) */
        u32 v = (u32)a;
        if (cur->euid && v != (b ? cur->gid : cur->uid) && v != (b ? cur->sgid : cur->suid)) return -EPERM;
        if (b) cur->egid = v; else cur->euid = v;
        return 0;
    }
    case SYS_setuid:
        if (cur->euid == 0) cur->uid = cur->euid = cur->suid = (u32)a;
        else if (a == cur->uid || a == cur->suid) cur->euid = (u32)a;
        else return -EPERM;
        return 0;
    case SYS_setgid:
        if (cur->euid == 0) cur->gid = cur->egid = cur->sgid = (u32)a;
        else if (a == cur->gid || a == cur->sgid) cur->egid = (u32)a;
        else return -EPERM;
        return 0;
    case SYS_setpgid: {
        int pid = a ? (int)a : cur->pid, g = b ? (int)b : pid;
        if (g < 0) return -EINVAL;
        struct proc *p = NULL; int groupe_ok = g == pid;
        for (int i = 0; i < NPROC; i++) if (procs[i].etat != LIBRE) {
            if (procs[i].pid == pid) p = &procs[i];
            if (procs[i].pgid == g && procs[i].sid == cur->sid) groupe_ok = 1;
        }
        if (!p || (p != cur && p->ppid != cur->pid)) return -ESRCH;
        if (p != cur && p->a_exec && !cur->a_exec) return -EACCES;
        if (p->sid != cur->sid || p->sid == p->pid || !groupe_ok) return -EPERM;
        p->pgid = g;
        return 0;
    }
    case SYS_getpgrp: return cur->pgid;
    case SYS_getpgid: case SYS_getsid: {
        for (int i = 0; i < NPROC; i++)
            if (procs[i].etat != LIBRE && procs[i].pid == (a ? (int)a : cur->pid))
                return c->rax == SYS_getsid ? procs[i].sid : procs[i].pgid;
        return -ESRCH;
    }
    case SYS_setsid:
        for (int i = 0; i < NPROC; i++) if (procs[i].etat != LIBRE && procs[i].pgid == cur->pid) return -EPERM;
        cur->sid = cur->pgid = cur->pid;
        return cur->pid;
    case SYS_getdents: {
        if (!(f = fd_get((int)a))) return -EBADF;
        if (!f->ip || !S_ISDIR(f->ip->mode)) return -ENOTDIR;
        struct { u32 ino; char nom[NAME_MAX + 1]; } e;
        u64 n = 0;
        while (n + sizeof(struct dirent) <= d && f->off < f->ip->size) {
            inode_lit(f->ip, &e, f->off, sizeof e);
            if (e.ino) {
                struct dirent de; memset(&de, 0, sizeof de);
                de.d_ino = e.ino; strlcpy(de.d_name, e.nom, sizeof de.d_name);
                if (copyout(b + n, &de, sizeof de)) return -EFAULT;
                n += sizeof de;
            }
            f->off += sizeof e;
        }
        return (long)n;
    }
    case SYS_sync: disque_sync(); return 0;
    case SYS_getpriority: return priorite((int)a, (int)b, 0, 0);
    case SYS_setpriority: return priorite((int)a, (int)b, 1, (int)d);
    case SYS_getrlimit: { struct noyau_limite l = { cur->lim_fichier, cur->lim_fichier_max }; return copyout(a, &l, sizeof l); }
    case SYS_setrlimit: {                   /* seule la taille de fichier se regle */
        struct noyau_limite l;
        if (copyin(&l, a, sizeof l)) return -EFAULT;
        if (l.cur > l.max) return -EINVAL;
        if (l.max > TAILLE_MAX) l.max = TAILLE_MAX;
        if (l.cur > TAILLE_MAX) l.cur = TAILLE_MAX;
        if (l.max > cur->lim_fichier_max && cur->euid) return -EPERM;
        cur->lim_fichier = l.cur; cur->lim_fichier_max = l.max;
        return 0;
    }
    case SYS_statvfs: { CHEMIN(p, a); if ((r = namei(p, &ip))) return r; return systeme_etat(ip, b); }
    case SYS_fichiers: return liste_fichiers(a, b);
    case SYS_procliste: {
        long n = 0;
        for (int i = 0; i < NPROC && n < (long)b; i++) {
            struct proc *p = &procs[i];
            if (p->etat == LIBRE) continue;
            struct procinfo pi = { p->pid, p->ppid, p->pgid, p->sid, p->uid, p->etat == ZOMBIE, p->utime + p->stime, "" };
            memcpy(pi.nom, p->nom, sizeof pi.nom);
            if (copyout(a + n * sizeof pi, &pi, sizeof pi)) return -EFAULT;
            n++;
        }
        return n;
    }
    case SYS_meminfo: {
        struct meminfo m = { pages_libres(), pages_totales(), 0, fs_nb_inodes(), nb_fichiers() };
        for (int i = 0; i < NPROC; i++) m.procs += procs[i].etat != LIBRE;
        return copyout(a, &m, sizeof m);
    }
    case SYS_arret:
        if (cur->euid) return -EPERM;
        disque_sync();
        kprintf("[noyau] arret\n");
        outw(0x604, 0x2000);            /* extinction ACPI de QEMU */
        for (;;) __asm__ volatile("cli; hlt");
    }
    return -ENOSYS;
}

void syscall(struct cadre *c)
{
    moi->tf = c;
    if (!abi_entree(c)) { signaux_livre(c, -1); return; }
    u64 num = c->rax;
    if (num == SYS_sigreturn) { sys_sigreturn(c); signaux_livre(c, -1); return; }
    long r = appel(c);
    if (num != SYS_execve || r) c->rax = r;
    else c->rax = 0, c->rflags &= ~1UL;
    if (r != -ERESTART && r != -ERESTART_NOHAND && (num != SYS_execve || r)) abi_sortie(c);
    signaux_livre(c, (int)num);
}
