/* Verrous consultatifs d'enregistrement (fcntl F_GETLK, F_SETLK, F_SETLKW) */
#include "k.h"
#define NVERROU 128
#define INFINI 0x7fffffffffffffffL
static struct verrou { struct inode *ip; int pid, type; long debut, fin; } v[NVERROU];  /* fin incluse */
static int attend_pid[NPROC];     /* detection d'interblocage : qui attend qui */

static struct verrou *conflit(struct inode *ip, int type, long a, long b)
{
    for (int i = 0; i < NVERROU; i++)
        if (v[i].ip == ip && v[i].pid != cur->pid && v[i].debut <= b && v[i].fin >= a && (type == F_WRLCK || v[i].type == F_WRLCK))
            return &v[i];
    return NULL;
}
static struct verrou *libre(void) { for (int i = 0; i < NVERROU; i++) if (!v[i].ip) return &v[i]; return NULL; }
/* retire [a, b] des verrous du processus, en coupant ceux qui depassent */
static int retire(struct inode *ip, long a, long b)
{
    for (int i = 0; i < NVERROU; i++) {
        struct verrou *x = &v[i];
        if (x->ip != ip || x->pid != cur->pid || x->debut > b || x->fin < a) continue;
        if (x->debut < a && x->fin > b) {
            struct verrou *n = libre();
            if (!n) return -ENOLCK;
            *n = *x; n->debut = b + 1; x->fin = a - 1;
        } else if (x->debut < a) x->fin = a - 1;
        else if (x->fin > b) x->debut = b + 1;
        else x->ip = NULL;
    }
    return 0;
}
void verrous_libere(struct inode *ip, int pid)
{
    int n = 0;
    for (int i = 0; i < NVERROU; i++) if (v[i].ip == ip && v[i].pid == pid) v[i].ip = NULL, n++;
    if (n) reveiller(v);
}
static int interblocage(int cible)
{
    for (int k = 0; k < NPROC && cible; k++) {
        if (cible == cur->pid) return 1;
        int suivant = 0;
        for (int i = 0; i < NFIL; i++) if (fils[i].etat == F_DORT && fils[i].canal == v && fils[i].p->pid == cible) suivant = attend_pid[fils[i].p - procs];
        cible = suivant;
    }
    return 0;
}
long verrou_fcntl(struct file *f, int cmd, u64 u)
{
    struct flock l;
    if (copyin(&l, u, sizeof l)) return -EFAULT;
    if (!f->ip || !S_ISREG(f->ip->mode)) return -EINVAL;
    long base = l.l_whence == SEEK_SET ? 0 : l.l_whence == SEEK_CUR ? (long)f->off : l.l_whence == SEEK_END ? (long)f->ip->size : -1;
    if (base < 0 || l.l_len < 0 || l.l_start > 0x40000000 || l.l_len > 0x40000000) return -EINVAL;
    long a = base + l.l_start, b = l.l_len ? a + l.l_len - 1 : INFINI;
    if (a < 0 || (l.l_type != F_RDLCK && l.l_type != F_WRLCK && l.l_type != F_UNLCK)) return -EINVAL;
    if (cmd == F_GETLK) {
        struct verrou *c = l.l_type == F_UNLCK ? NULL : conflit(f->ip, l.l_type, a, b);
        if (!c) l.l_type = F_UNLCK;
        else {
            l.l_type = c->type; l.l_whence = SEEK_SET; l.l_start = c->debut;
            l.l_len = c->fin == INFINI ? 0 : c->fin - c->debut + 1; l.l_pid = c->pid;
        }
        return copyout(u, &l, sizeof l);
    }
    int acc = f->flags & O_ACCMODE;
    if ((l.l_type == F_RDLCK && acc == O_WRONLY) || (l.l_type == F_WRLCK && acc == O_RDONLY)) return -EBADF;
    struct verrou *c;
    while (l.l_type != F_UNLCK && (c = conflit(f->ip, l.l_type, a, b))) {
        if (cmd == F_SETLK) return -EAGAIN;
        if (interblocage(c->pid)) return -EDEADLK;
        attend_pid[cur - procs] = c->pid;
        if (dormir(v)) return -ERESTART;
    }
    int r = retire(f->ip, a, b);
    if (r) return r;
    if (l.l_type != F_UNLCK) {
        struct verrou *n = libre();
        if (!n) return -ENOLCK;
        *n = (struct verrou){ f->ip, cur->pid, l.l_type, a, b };
    }
    reveiller(v);
    return 0;
}
