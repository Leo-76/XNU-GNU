/* Signaux POSIX : envoi, masques, gestionnaires, arret et reprise (controle des travaux) */
#include "k.h"
#define NON_MASQUABLES (BIT(SIGKILL) | BIT(SIGSTOP))
#define SIG_ARRET (BIT(SIGSTOP) | BIT(SIGTSTP) | BIT(SIGTTIN) | BIT(SIGTTOU))

static int ignore_par_defaut(int s) { return s == SIGCHLD || s == SIGCONT || s == SIGURG || s == SIGWINCH; }
static int ignore(struct proc *p, int s)
{
    sighandler_t h = p->act[s].sa_handler;
    return h == SIG_IGN || (h == SIG_DFL && ignore_par_defaut(s));
}
void signal_purge(struct proc *p, int s)
{
    int j = 0;
    for (int i = 0; i < p->nfile; i++) if (p->file[i].si_signo != s) p->file[j++] = p->file[i];
    p->nfile = j; p->pending &= ~BIT(s);
    for (int i = 0; i < NFIL; i++) if (fils[i].etat != F_LIBRE && fils[i].p == p) fils[i].pending &= ~BIT(s);
}
/* retire un exemplaire du signal s en attente pour le fil t et rend son information */
int signal_prend(struct fil *t, int s, siginfo_t *i)
{
    struct proc *p = t->p;
    memset(i, 0, sizeof *i); i->si_signo = s;
    if (t->pending & BIT(s)) {                  /* signal adresse a ce fil */
        t->pending &= ~BIT(s); i->si_code = SI_TKILL; i->si_pid = p->pid; i->si_uid = p->uid;
        return s;
    }
    if (s < SIGRTMIN) { *i = p->info[s]; i->si_signo = s; p->pending &= ~BIT(s); return s; }
    int pris = -1, restent = 0;
    for (int k = 0; k < p->nfile; k++) if (p->file[k].si_signo == s) { if (pris < 0) pris = k; else restent = 1; }
    if (pris >= 0) {
        *i = p->file[pris];
        for (int k = pris; k + 1 < p->nfile; k++) p->file[k] = p->file[k + 1];
        p->nfile--;
    }
    if (!restent) p->pending &= ~BIT(s);
    return s;
}
static int du_processus(struct fil *f, struct proc *p) { return f->etat != F_LIBRE && f->p == p; }
static int veut(struct fil *f, int s) { return !(f->bloques & BIT(s)) || (f->attendu & BIT(s)); }
static void interrompt(struct fil *f) { if (f->etat == F_DORT) f->interrompu = 1, f->etat = F_PRET, f->canal = NULL; }
/* effets immediats d'un envoi ; renvoie 0 s'il faut jeter le signal */
static int recevable(struct proc *p, int s)
{
    int bloque = 0;
    for (int i = 0; i < NFIL; i++) if (du_processus(&fils[i], p)) {
        if (s == SIGCONT) fils[i].pending &= ~SIG_ARRET;
        if (BIT(s) & SIG_ARRET) fils[i].pending &= ~BIT(SIGCONT);
        if (fils[i].bloques & BIT(s)) bloque = 1;
    }
    if (s == SIGCONT) { p->pending &= ~SIG_ARRET; if (p->etat == ARRETE) p->etat = VIVANT; }
    if (BIT(s) & SIG_ARRET) p->pending &= ~BIT(SIGCONT);
    if (s == SIGKILL && p->etat == ARRETE) p->etat = VIVANT;
    if (p->pid == 1 && p->act[s].sa_handler == SIG_DFL) return 0;   /* init est protege */
    return !ignore(p, s) || bloque;
}
/* signal adresse au processus : un fil qui ne le bloque pas s'en charge */
int signal_info(struct proc *p, int s, const siginfo_t *info)
{
    if (!p || p->etat == LIBRE || p->etat == ZOMBIE) return 0;
    if (!recevable(p, s)) return 0;
    if (s >= SIGRTMIN) {
        if (p->nfile >= SIGQUEUE_MAX) return -EAGAIN;
        p->file[p->nfile] = *info; p->file[p->nfile++].si_signo = s;
    } else if (!(p->pending & BIT(s))) p->info[s] = *info;
    p->pending |= BIT(s);
    for (int i = 0; i < NFIL; i++) if (du_processus(&fils[i], p) && veut(&fils[i], s) && fils[i].etat == F_PRET) return 0;
    for (int i = 0; i < NFIL; i++) if (du_processus(&fils[i], p) && veut(&fils[i], s)) { interrompt(&fils[i]); break; }
    return 0;
}
/* signal adresse a un fil precis (pthread_kill) */
int signal_fil(struct fil *f, int s)
{
    if (!recevable(f->p, s)) return 0;
    f->pending |= BIT(s);
    if (veut(f, s)) interrompt(f);
    return 0;
}
void signal_envoie(struct proc *p, int s)
{
    siginfo_t i; memset(&i, 0, sizeof i);
    i.si_signo = s; i.si_code = SI_USER;
    if (cur) { i.si_pid = cur->pid; i.si_uid = cur->uid; }
    signal_info(p, s, &i);
}
int signal_groupe(int pgid, int s)
{
    int n = 0;
    for (int i = 0; i < NPROC; i++)
        if (procs[i].etat != LIBRE && procs[i].pgid == pgid) { n++; if (s) signal_envoie(&procs[i], s); }
    return n;
}
int signal_en_attente(struct fil *f) { return ((f->pending | f->p->pending) & ~f->bloques) != 0; }

int signal_permis(struct proc *, int);
static int permis(struct proc *p, int s)
{
    return cur->euid == 0 || cur->uid == p->uid || cur->euid == p->uid || cur->uid == p->suid || cur->euid == p->suid
        || (s == SIGCONT && p->sid == cur->sid);
}
long sys_kill(int pid, int s)
{
    if (s < 0 || s >= NSIG) return -EINVAL;
    int vus = 0, envoyes = 0;
    for (int i = 0; i < NPROC; i++) {
        struct proc *p = &procs[i];
        if (p->etat == LIBRE) continue;
        if (pid > 0 ? p->pid != pid : pid == 0 ? p->pgid != cur->pgid : pid == -1 ? (p->pid == 1 || p == cur) : p->pgid != -pid)
            continue;
        vus++;
        if (!permis(p, s)) continue;
        envoyes++;
        if (s) signal_envoie(p, s);
    }
    return !vus ? -ESRCH : !envoyes ? -EPERM : 0;
}

/* cadre pose sur la pile du programme : adresse de retour, puis de quoi tout restaurer */
struct cadre_signal { u64 retour; struct cadre cadre; u64 masque; siginfo_t info; u8 fpu[512]; };
static u8 fpu_tampon[512] __attribute__((aligned(16)));      /* le noyau n'est pas preemptible */

/* SIGCHLD avec ce qui est arrive au fils */
void signal_fils(struct proc *pere, struct proc *fils_, int code, int statut)
{
    siginfo_t i; memset(&i, 0, sizeof i);
    i.si_signo = SIGCHLD; i.si_code = code; i.si_status = statut; i.si_pid = fils_->pid; i.si_uid = fils_->uid;
    signal_info(pere, SIGCHLD, &i);
}
static void arrete(int s)
{
    cur->etat = ARRETE; moi->etat = F_PRET; cur->sig_arret = s; cur->arret_signale = 0;
    for (int i = 0; i < NPROC; i++) if (procs[i].etat != LIBRE && procs[i].pid == cur->ppid) {
        if (!(procs[i].act[SIGCHLD].sa_flags & SA_NOCLDSTOP)) signal_fils(&procs[i], cur, CLD_STOPPED, s);
        reveiller(&procs[i]);
    }
    sched();                     /* reprend apres SIGCONT ou SIGKILL */
}
/* appel >= 0 : numero de l'appel systeme en cours, a relancer ou a faire echouer avec EINTR */
void signaux_livre(struct cadre *c, int appel)
{
    int relance = appel >= 0 && ((long)c->rax == -ERESTART || (long)c->rax == -ERESTART_NOHAND);
    int sans = relance && (long)c->rax == -ERESTART_NOHAND;
    while (signal_en_attente(moi)) {
        int s = __builtin_ctzl((moi->pending | cur->pending) & ~moi->bloques) + 1;
        siginfo_t info;
        signal_prend(moi, s, &info);
        struct sigaction a = cur->act[s];
        if (s == SIGKILL) proc_exit(s);
        if (s == SIGSTOP) { arrete(s); continue; }
        if (a.sa_handler == SIG_IGN) continue;
        if (a.sa_handler == SIG_DFL) {
            if (ignore_par_defaut(s)) continue;
            if (BIT(s) & SIG_ARRET) { arrete(s); continue; }
            proc_exit(s);
        }
        if (relance) {
            if (!sans && (a.sa_flags & SA_RESTART)) { c->rax = abi_relance(appel); c->rip -= 2; }
            else { c->rax = -EINTR; abi_sortie(c); }
            relance = 0;
            moi->sommeil = 0;
        }
        /* une adresse hors zone ferait fauter iretq dans le noyau */
        if ((u64)a.sa_handler >= USER_TOP) proc_exit(SIGSEGV);
        struct cadre_signal f;
        f.retour = (u64)a.sa_restorer;
        f.cadre = *c;
        f.masque = moi->a_masque_sauve ? moi->masque_sauve : moi->bloques;
        moi->a_masque_sauve = 0;
        f.info = info;
        fpu_garde(fpu_tampon); memcpy(f.fpu, fpu_tampon, 512);
        u64 haut = c->rsp - 128, base = (u64)moi->pile_sig.ss_sp;
        if ((a.sa_flags & SA_ONSTACK) && !(moi->pile_sig.ss_flags & SS_DISABLE) && moi->pile_sig.ss_size
            && !(c->rsp > base && c->rsp <= base + moi->pile_sig.ss_size)) haut = base + moi->pile_sig.ss_size;
        u64 sp = ((haut - sizeof f) & ~15UL) - 8;
        if (copyout(sp, &f, sizeof f)) proc_exit(SIGSEGV);
        moi->bloques |= (a.sa_mask | ((a.sa_flags & SA_NODEFER) ? 0 : BIT(s))) & ~NON_MASQUABLES;
        if (a.sa_flags & SA_RESETHAND) cur->act[s].sa_handler = SIG_DFL;
        fpu_rend(fpu_neuf);              /* le gestionnaire part d'un etat propre */
        c->rsp = sp; c->rip = (u64)a.sa_handler; c->rdi = s;
        c->rsi = sp + __builtin_offsetof(struct cadre_signal, info); c->rdx = sp + __builtin_offsetof(struct cadre_signal, masque);
        return;
    }
    if (relance) { c->rax = abi_relance(appel); c->rip -= 2; }        /* aucun gestionnaire : on recommence */
    if (moi->a_masque_sauve) { moi->bloques = moi->masque_sauve; moi->a_masque_sauve = 0; }
}
void sys_sigreturn(struct cadre *c)
{
    struct cadre_signal f;
    /* le retour du gestionnaire a depile l'adresse de retour */
    if (copyin(&f, c->rsp - 8, sizeof f)) proc_exit(SIGSEGV);
    moi->bloques = f.masque & ~NON_MASQUABLES;
    memcpy(fpu_tampon, f.fpu, 512);
    /* un bit reserve de MXCSR ferait fauter fxrstor dans le noyau */
    u32 permis = *(u32 *)(fpu_neuf + 28);
    *(u32 *)(fpu_tampon + 24) &= permis ? permis : 0xFFBF;
    fpu_rend(fpu_tampon);
    u64 cs = c->cs, ss = c->ss;
    *c = f.cadre;
    c->cs = cs; c->ss = ss; c->rflags = (c->rflags & 0xCD5) | 0x202;   /* aucune elevation de privilege */
    if (c->rip >= USER_TOP) proc_exit(SIGSEGV);
}
