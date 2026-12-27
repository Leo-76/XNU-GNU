/* Processus : table, ordonnanceur a tour de role, fork, exit, wait.
   Le noyau n'est pas preemptible (interruptions coupees), comme les UNIX d'origine. */
#include "k.h"
struct proc procs[NPROC], *cur;
struct fil fils[NFIL], *moi;
static u64 ctx_ordo;
static u8 piles[NFIL][KPILE] __attribute__((aligned(16)));
static int prochain_pid = 1;
extern void retour_trap(void);
void tss_pile(u64);

void proc_init(void) { for (int i = 0; i < NFIL; i++) fils[i].kpile = piles[i]; }

static int pid_pris(int pid)
{
    for (int i = 0; i < NPROC; i++)
        if (procs[i].etat != LIBRE && (procs[i].pid == pid || procs[i].pgid == pid || procs[i].sid == pid)) return 1;
    for (int i = 0; i < NFIL; i++) if (fils[i].etat != F_LIBRE && fils[i].tid == pid) return 1;
    return 0;
}
/* numeros communs aux processus et aux fils */
int pid_nouveau(void)
{
    while (pid_pris(prochain_pid)) prochain_pid++;
    int n = prochain_pid++;
    if (prochain_pid > 30000) prochain_pid = 2;
    return n;
}
/* un fil neuf du processus p ; il reste endormi tant que l'appelant ne le declare pas pret */
struct fil *fil_alloue(struct proc *p)
{
    for (int i = 0; i < NFIL; i++) if (fils[i].etat == F_LIBRE) {
        struct fil *f = &fils[i]; u8 *pile = f->kpile;
        memset(f, 0, sizeof *f);
        f->kpile = pile; f->p = p; f->etat = F_DORT;
        memcpy(f->fpu, fpu_neuf, sizeof f->fpu);
        /* pile noyau initiale : swtch "revient" dans retour_trap avec le cadre utilisateur */
        f->tf = (struct cadre *)(pile + KPILE) - 1;
        u64 *s = (u64 *)f->tf;
        *--s = (u64)retour_trap;
        for (int j = 0; j < 6; j++) *--s = 0;
        f->ksp = (u64)s;
        return f;
    }
    return NULL;
}
void fil_libere(struct fil *f)
{
    if (f->tenu) { struct file *t = f->tenu; f->tenu = NULL; file_ferme(t); }
    f->etat = F_LIBRE; f->canal = NULL;
}
/* exit et execve : tous les fils sauf le courant disparaissent */
void autres_fils_tues(void)
{
    for (int i = 0; i < NFIL; i++) if (fils[i].etat != F_LIBRE && fils[i].p == cur && &fils[i] != moi) robuste_libere(&fils[i]), fil_libere(&fils[i]);
}
struct proc *proc_alloue(void)
{
    for (int i = 0; i < NPROC; i++) if (procs[i].etat == LIBRE) {
        struct proc *p = &procs[i];
        memset(p, 0, sizeof *p);
        p->pid = pid_nouveau();
        p->lim_fichier = p->lim_fichier_max = TAILLE_MAX;
        p->etat = VIVANT;
        return p;
    }
    return NULL;
}

static int executable(struct fil *f) { return f->etat == F_PRET && f->p->etat == VIVANT; }
/* nice > 0 : le fil laisse passer des tours ; nice < 0 : il garde le processeur plus de tics. 0 : rien ne change. */
static int saute_tour(struct fil *f)
{
    if (f->p->nice <= 0 || f->passe >= (f->p->nice + 3) / 4) return 0;
    f->passe++;
    return 1;
}
void ordonnanceur(void)
{
    static int dernier;
    for (;;) {
        int trouve = 0;
        int haute = -1;
        for (int i = 0; i < NFIL; i++) if (executable(&fils[i]) && fils[i].prio > haute) haute = fils[i].prio;
        for (int k = 1; k <= NFIL; k++) {
            int i = (dernier + k) % NFIL;
            if (!executable(&fils[i]) || fils[i].prio < haute) continue;
            if (saute_tour(&fils[i])) { trouve = 2; continue; }
            fils[i].passe = 0;
            dernier = i; moi = &fils[i]; cur = moi->p; trouve = 1;
            vm_active(cur->pml4);
            msr_fs(moi->fsbase);
            tss_pile((u64)(moi->kpile + KPILE));
            fpu_rend(moi->fpu);           /* le noyau n'emploie pas ces registres : ils restent au fil */
            swtch(&ctx_ordo, moi->ksp);
            fpu_garde(moi->fpu);
            vm_noyau(); cur = NULL; moi = NULL;
            break;
        }
        if (!trouve) __asm__ volatile("sti; hlt; cli");
    }
}
void sched(void) { swtch(&moi->ksp, ctx_ordo); }
void yield(void) { moi->etat = F_PRET; sched(); }
/* au tic : un fil SCHED_FIFO ne cede qu'a plus prioritaire que lui */
void preempte(void)
{
    if (moi->politique == SCHED_FIFO) {
        int i = 0;
        while (i < NFIL && !(executable(&fils[i]) && fils[i].prio > moi->prio)) i++;
        if (i == NFIL) return;
    }
    if (moi->p->nice < 0 && ++moi->tranche <= -moi->p->nice / 4) return;
    moi->tranche = 0;
    yield();
}
/* renvoie -ERESTART si un signal interrompt l'attente */
int dormir(void *canal)
{
    if (signal_en_attente(moi)) return -ERESTART;
    moi->canal = canal; moi->interrompu = 0; moi->etat = F_DORT;
    sched();
    moi->canal = NULL;
    return moi->interrompu ? -ERESTART : 0;
}
/* reveille au plus n fils endormis sur canal, les plus prioritaires d'abord */
int reveiller_n(void *canal, int n)
{
    int k = 0;
    for (; k < n; k++) {
        struct fil *choisi = NULL;
        for (int i = 0; i < NFIL; i++) if (fils[i].etat == F_DORT && fils[i].canal == canal && (!choisi || fils[i].prio > choisi->prio)) choisi = &fils[i];
        if (!choisi) break;
        choisi->etat = F_PRET; choisi->canal = NULL;
    }
    return k;
}
void reveiller(void *canal) { reveiller_n(canal, NFIL); }

/* active x87 et SSE, et releve l'etat de depart donne a tout programme */
u8 fpu_neuf[512] __attribute__((aligned(16)));
void fpu_init(void)
{
    u64 cr0, cr4; u32 mxcsr = 0x1F80;
    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 = (cr0 & ~((u64)(1 << 2) | (1 << 3))) | (1 << 1) | (1 << 5);      /* ni EM ni TS ; MP et NE */
    __asm__ volatile("mov %0, %%cr0" :: "r"(cr0));
    __asm__ volatile("mov %%cr4, %0" : "=r"(cr4));
    cr4 |= (1 << 9) | (1 << 10);                                       /* OSFXSR, OSXMMEXCPT */
    __asm__ volatile("mov %0, %%cr4" :: "r"(cr4));
    __asm__ volatile("fninit; ldmxcsr %0" :: "m"(mxcsr));
    fpu_garde(fpu_neuf);
}
int sys_fork(void)
{
    struct proc *p = proc_alloue();
    if (!p) return -EAGAIN;
    struct fil *f = fil_alloue(p);
    if (f) p->pml4 = vm_nouveau();
    if (!f || !p->pml4 || vm_copie(p->pml4, cur->pml4)) {
        int r = f ? -ENOMEM : -EAGAIN;
        if (p->pml4) vm_detruit(p->pml4);
        if (f) f->etat = F_LIBRE;
        p->etat = LIBRE; return r;
    }
    *f->tf = *moi->tf; abi_fils(f->tf);
    fpu_garde(f->fpu);                  /* le fils herite l'etat flottant */
    f->tid = p->pid;
    p->ppid = cur->pid; p->pgid = cur->pgid; p->sid = cur->sid;
    for (int i = 0; i < OPEN_MAX; i++) if ((p->fd[i] = cur->fd[i])) p->fd[i]->refs++;
    p->cloexec = cur->cloexec; p->cwd = iget(cur->cwd); p->umask = cur->umask;
    p->nice = cur->nice; p->lim_fichier = cur->lim_fichier; p->lim_fichier_max = cur->lim_fichier_max;
    memcpy(p->nom, cur->nom, sizeof p->nom);
    p->uid = cur->uid; p->euid = cur->euid; p->suid = cur->suid;
    p->gid = cur->gid; p->egid = cur->egid; p->sgid = cur->sgid;
    memcpy(p->groupes, cur->groupes, sizeof p->groupes); p->ngroupes = cur->ngroupes;
    p->brk = cur->brk; p->brk_debut = cur->brk_debut;
    regions_copie(p, cur);
    memcpy(p->act, cur->act, sizeof p->act);
    f->bloques = moi->bloques;          /* les signaux en attente et l'alarme ne sont pas herites */
    f->pile_sig = moi->pile_sig; f->politique = moi->politique; f->prio = moi->prio; f->fsbase = moi->fsbase;
    f->etat = F_PRET;
    return p->pid;
}

/* groupe orphelin : aucun membre n'a de pere dans la meme session mais hors du groupe */
int groupe_orphelin(int pgid, struct proc *mourant)
{
    for (int i = 0; i < NPROC; i++) {
        struct proc *p = &procs[i];
        if (p->etat == LIBRE || p->etat == ZOMBIE || p == mourant || p->pgid != pgid) continue;
        for (int j = 0; j < NPROC; j++) {
            struct proc *q = &procs[j];
            if (q->etat != LIBRE && q->etat != ZOMBIE && q != mourant && q->pid == p->ppid && q->pid != 1
                && q->sid == p->sid && q->pgid != pgid) return 0;
        }
    }
    return 1;
}
static void previent_orphelins(int pgid)
{
    int arrete = 0;
    for (int i = 0; i < NPROC; i++) arrete |= procs[i].etat == ARRETE && procs[i].pgid == pgid;
    if (arrete && groupe_orphelin(pgid, cur)) { signal_groupe(pgid, SIGHUP); signal_groupe(pgid, SIGCONT); }
}

static void libere(struct proc *p) { p->etat = LIBRE; p->pid = p->pgid = p->sid = 0; }

void proc_exit(int statut)
{
    if (cur->pid == 1) { kprintf("[noyau] init s'est termine (statut %d)\n", statut); panique("init mort"); }
    autres_fils_tues();
    robuste_libere(moi);
    if (moi->tenu) { struct file *t = moi->tenu; moi->tenu = NULL; file_ferme(t); }
    for (int i = 0; i < OPEN_MAX; i++) if (cur->fd[i]) { file_ferme(cur->fd[i]); cur->fd[i] = NULL; }
    regions_libere(cur);
    iput(cur->cwd); cur->cwd = NULL;
    if (cur->sid == cur->pid) tty_fin_session(cur->sid);
    vm_noyau(); vm_detruit(cur->pml4); cur->pml4 = NULL;
    struct proc *pere = NULL, *init = NULL;
    for (int i = 0; i < NPROC; i++) if (procs[i].etat != LIBRE) {
        if (procs[i].pid == 1) init = &procs[i];
        if (procs[i].pid == cur->ppid) pere = &procs[i];
    }
    /* les orphelins sont adoptes par init */
    for (int i = 0; i < NPROC; i++) if (procs[i].etat != LIBRE && procs[i].ppid == cur->pid) {
        procs[i].ppid = 1;
        if (procs[i].etat == ZOMBIE) { signal_envoie(init, SIGCHLD); reveiller(init); }
        if (procs[i].pgid != cur->pgid) previent_orphelins(procs[i].pgid);
    }
    previent_orphelins(cur->pgid);
    cur->statut = statut; cur->etat = ZOMBIE;
    if (pere) {
        int oublie = pere->act[SIGCHLD].sa_handler == SIG_IGN || (pere->act[SIGCHLD].sa_flags & SA_NOCLDWAIT);
        if (statut & 0x7f) signal_fils(pere, cur, CLD_KILLED, statut & 0x7f);
        else signal_fils(pere, cur, CLD_EXITED, statut >> 8);
        reveiller(pere);
        if (oublie) libere(cur);        /* pas de zombie si le pere ignore SIGCHLD */
    }
    moi->etat = F_LIBRE;               /* sa pile noyau sert encore jusqu'au changement de contexte */
    sched();
    panique("un zombie s'est reveille");
}

long sys_wait4(int pid, u64 ustat, int options)
{
    if (ustat && !user_ok(ustat, 4, 1)) return -EFAULT;
    int interrompu = 0;
    for (;;) {
        int enfants = 0;
        for (int i = 0; i < NPROC; i++) {
            struct proc *p = &procs[i];
            if (p->etat == LIBRE || p->ppid != cur->pid) continue;
            if (pid > 0 && p->pid != pid) continue;
            if (pid == 0 && p->pgid != cur->pgid) continue;
            if (pid < -1 && p->pgid != -pid) continue;
            enfants++;
            int st, id = p->pid;
            if (p->etat == ZOMBIE) {
                st = p->statut;
                cur->cutime += p->utime + p->cutime; cur->cstime += p->stime + p->cstime;
                libere(p);
            } else if (p->etat == ARRETE && (options & WUNTRACED) && !p->arret_signale) {
                p->arret_signale = 1; st = 0x7f | (p->sig_arret << 8);
            } else continue;
            if (ustat) *(i32 *)ustat = st;
            return id;
        }
        if (!enfants) return -ECHILD;
        if (options & WNOHANG) return 0;
        /* un fils devenu pret pendant le meme reveil passe avant l'interruption */
        if (interrompu) return -ERESTART;
        interrompu = dormir(cur);
    }
}
