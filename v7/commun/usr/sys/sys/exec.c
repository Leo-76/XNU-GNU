/* execve : charge un executable ELF64 statique (ou un script #!) avec argv et envp */
#include "k.h"
struct ehdr { u8 ident[16]; u16 type, machine; u32 version; u64 entry, phoff, shoff; u32 flags; u16 ehsize, phentsize, phnum, shentsize, shnum, shstrndx; };
struct phdr { u32 type, flags; u64 offset, vaddr, paddr, filesz, memsz, align; };
/* les chaines des arguments sont d'abord rassemblees dans le noyau */
struct args { char buf[ARG_MAX]; int n, argc, envc; };
static struct args args;          /* noyau non preemptible et aucune attente pendant execve */

static int ajoute(const char *s)
{
    u64 l = strlen(s) + 1;
    if (args.n + l > ARG_MAX) return -E2BIG;
    memcpy(args.buf + args.n, s, l); args.n += (int)l;
    return 0;
}
static int ajoute_user(u64 uptr, int *nb)
{
    if (!uptr) return 0;
    for (;; uptr += 8, ++*nb) {
        u64 p;
        if (copyin(&p, uptr, 8)) return -EFAULT;
        if (!p) return 0;
        int l = copyinstr(args.buf + args.n, p, ARG_MAX - args.n);
        if (l < 0) return l == -ENAMETOOLONG ? -E2BIG : l;
        args.n += l + 1;
        if (*nb > 500) return -E2BIG;
    }
}

static int charge(struct inode *ip, u64 *pml4, u64 *entree, u64 *fin)
{
    struct ehdr h; struct phdr ph;
    if (inode_lit(ip, &h, 0, sizeof h) != sizeof h || memcmp(h.ident, "\177ELF\2\1", 6) || h.type != 2 || h.machine != 62) return -ENOEXEC;
    *fin = USER_BASE;
    for (int i = 0; i < h.phnum; i++) {
        if (inode_lit(ip, &ph, h.phoff + i * sizeof ph, sizeof ph) != sizeof ph) return -ENOEXEC;
        if (ph.type != 1 || !ph.memsz) continue;
        if (ph.vaddr < USER_BASE || ph.vaddr >= USER_TOP || ph.memsz > 0x1000000 || ph.filesz > ph.memsz || ph.vaddr + ph.memsz > USER_BASE + 0x10000000) return -ENOEXEC;
        for (u64 a = ph.vaddr & ~(PAGE - 1); a < ph.vaddr + ph.memsz; a += PAGE)
            if (vm_map(pml4, a, ph.flags & 2)) return -ENOMEM;
        for (u64 fait = 0; fait < ph.filesz;) {
            u64 va = ph.vaddr + fait, k = PAGE - (va & (PAGE - 1));
            if (k > ph.filesz - fait) k = ph.filesz - fait;
            if (inode_lit(ip, (void *)vm_phys(pml4, va, 0), ph.offset + fait, k) != (long)k) return -ENOEXEC;
            fait += k;
        }
        if (ph.vaddr + ph.memsz > *fin) *fin = ph.vaddr + ph.memsz;
    }
    *entree = h.entry;
    return h.entry >= USER_BASE && h.entry < *fin ? 0 : -ENOEXEC;
}
static void ecrit_va(u64 *pml4, u64 va, const void *s, u64 n)
{
    for (u64 i = 0; i < n; i++) *(u8 *)vm_phys(pml4, va + i, 0) = ((const u8 *)s)[i];
}

/* remplace l'image du processus courant par le contenu de args */
static long execute(const char *chemin)
{
    struct inode *ip; int r;
    char interp[PATH_MAX], opt[64] = "";
    for (int niveau = 0;; niveau++) {
        if ((r = namei(chemin, &ip))) return r;
        if (!S_ISREG(ip->mode)) return -EACCES;
        if ((r = permission(ip, X_OK))) return r;
        char l[PATH_MAX + 64]; long n = inode_lit(ip, l, 0, sizeof l - 1);
        if (n < 2 || l[0] != '#' || l[1] != '!') break;
        if (niveau) return -ENOEXEC;
        l[n] = 0;
        char *p = l + 2; int k = 0;
        while (*p == ' ') p++;
        while (*p && *p != ' ' && *p != '\n' && k < PATH_MAX - 1) interp[k++] = *p++;
        interp[k] = 0; k = 0;
        while (*p == ' ') p++;
        while (*p && *p != '\n' && k < 63) opt[k++] = *p++;
        opt[k] = 0;
        /* argv devient : interpreteur [option] chemin argv[1..] */
        static char tmp[ARG_MAX];
        int saut = args.argc ? (int)strlen(args.buf) + 1 : 0, reste = args.n - saut;
        memcpy(tmp, args.buf + saut, reste);
        args.n = 0;
        if (ajoute(interp) || (opt[0] && ajoute(opt)) || ajoute(chemin) || args.n + reste > ARG_MAX) return -E2BIG;
        memcpy(args.buf + args.n, tmp, reste); args.n += reste;
        args.argc += (opt[0] ? 2 : 1) + (args.argc ? 0 : 1);
        chemin = interp;
    }
    char nom[32];                /* copie avant de quitter l'ancien espace */
    const char *base = chemin;
    for (const char *p = chemin; *p; p++) if (*p == '/') base = p + 1;
    strlcpy(nom, base, sizeof nom);
    u64 *pml4 = vm_nouveau(), entree, fin;
    if (!pml4) return -ENOMEM;
    if ((r = charge(ip, pml4, &entree, &fin))) goto echec;
    for (int i = 1; i <= USER_PILE_PAGES; i++) if ((r = vm_map(pml4, USER_PILE_HAUT - i * PAGE, 1))) goto echec;
    /* pile : chaines, puis argc, argv[], NULL, envp[], NULL */
    u64 chaines = USER_PILE_HAUT - args.n;
    ecrit_va(pml4, chaines, args.buf, args.n);
    int mots = 1 + args.argc + 1 + args.envc + 1;
    u64 sp = (chaines - mots * 8UL) & ~15UL, a = sp, v = args.argc;
    ecrit_va(pml4, a, &v, 8); a += 8;
    char *s = args.buf;
    for (int i = 0; i < args.argc + args.envc; i++) {
        v = chaines + (s - args.buf); ecrit_va(pml4, a, &v, 8); a += 8;
        if (i == args.argc - 1) a += 8;
        s += strlen(s) + 1;
    }
    /* les mots NULL sont deja nuls : pages neuves */
    autres_fils_tues();
    robuste_libere(moi);
    regions_libere(cur);
    moi->tid = cur->pid; moi->fsbase = 0; msr_fs(0);
    u64 *ancien = cur->pml4;
    cur->pml4 = pml4; vm_active(pml4);
    if (ancien) vm_detruit(ancien);
    cur->brk = cur->brk_debut = (fin + PAGE - 1) & ~(PAGE - 1);
    memset(&moi->pile_sig, 0, sizeof moi->pile_sig); memset(cur->minuteurs, 0, sizeof cur->minuteurs);
    for (int i = 0; i < NSIG; i++) if (cur->act[i].sa_handler != SIG_IGN) memset(&cur->act[i], 0, sizeof cur->act[i]);
    for (int i = 0; i < OPEN_MAX; i++) if (cur->cloexec & (1u << i)) sys_close(i);
    if (ip->mode & S_ISUID) cur->euid = ip->uid;
    if (ip->mode & S_ISGID) cur->egid = ip->gid;
    cur->suid = cur->euid; cur->sgid = cur->egid;
    cur->a_exec = 1;
    fpu_rend(fpu_neuf);
    memcpy(cur->nom, nom, sizeof cur->nom);
    struct cadre *c = moi->tf;
    memset(c, 0, sizeof *c);
    c->rip = entree; c->rsp = sp; c->cs = 0x1B; c->ss = 0x23; c->rflags = 0x202;
    return 0;
echec:
    vm_detruit(pml4);
    return r;
}
long sys_execve(const char *chemin, u64 argv, u64 envp)
{
    args.n = args.argc = args.envc = 0;
    int r = ajoute_user(argv, &args.argc);
    if (!r) r = ajoute_user(envp, &args.envc);
    return r ? r : execute(chemin);
}
long exec_noyau(const char *chemin, char *const argv[], char *const envp[])
{
    args.n = args.argc = args.envc = 0;
    for (; argv[args.argc]; args.argc++) if (ajoute(argv[args.argc])) return -E2BIG;
    for (; envp[args.envc]; args.envc++) if (ajoute(envp[args.envc])) return -E2BIG;
    return execute(chemin);
}
