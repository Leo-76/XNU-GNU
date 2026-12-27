/* Minuteurs POSIX, attente synchrone de signaux, pile de signal et ordonnancement */
#include "k.h"
#define NS_TIC (1000000000 / HZ)
static int delai_valide(const struct timespec *t) { return t->tv_sec >= 0 && t->tv_nsec >= 0 && t->tv_nsec < 1000000000; }
static u64 en_tics(const struct timespec *t) { return t->tv_sec * HZ + (t->tv_nsec + NS_TIC - 1) / NS_TIC; }
static struct timespec en_temps(u64 n) { struct timespec t = { n / HZ, (n % HZ) * NS_TIC }; return t; }

/* appele a chaque tic pour chaque processus */
void temps_tic(struct proc *p)
{
    for (int i = 0; i < TIMER_MAX; i++) {
        struct minuteur *m = &p->minuteurs[i];
        if (!m->pris || !m->fin || tics < m->fin) continue;
        m->fin = m->periode ? m->fin + m->periode : 0;
        if (m->notifie != SIGEV_SIGNAL) continue;
        int deja = 0;
        if (m->signo >= SIGRTMIN) { for (int k = 0; k < p->nfile; k++) deja |= p->file[k].si_signo == m->signo && p->file[k].si_code == SI_TIMER; }
        else deja = (p->pending & BIT(m->signo)) != 0;
        if (deja) { m->perdus++; continue; }
        siginfo_t s; memset(&s, 0, sizeof s);
        s.si_signo = m->signo; s.si_code = SI_TIMER; s.si_value = m->valeur;
        signal_info(p, m->signo, &s);
    }
}
static void lit_minuteur(struct minuteur *m, struct itimerspec *v)
{
    v->it_interval = en_temps(m->periode);
    v->it_value = en_temps(m->fin > tics ? m->fin - tics : 0);
}
static struct minuteur *minuteur(u64 i) { return i < TIMER_MAX && cur->minuteurs[i].pris ? &cur->minuteurs[i] : NULL; }
/* le fil qui represente un processus pour l'ordonnancement : le premier, sinon un autre */
static struct fil *chef(struct proc *p)
{
    struct fil *c = &fils[0];
    for (int i = 0; i < NFIL; i++) if (fils[i].etat != F_LIBRE && fils[i].p == p) { c = &fils[i]; if (c->tid == p->pid) break; }
    return c;
}
static long regle(u64 pid, int politique, int prio, int change_politique)
{
    struct proc *p = NULL;
    for (int i = 0; i < NPROC; i++) if (procs[i].etat != LIBRE && procs[i].pid == (pid ? (int)pid : cur->pid)) p = &procs[i];
    if (!p) return -ESRCH;
    if (!change_politique) politique = chef(p)->politique;
    if (politique < SCHED_OTHER || politique > SCHED_RR) return -EINVAL;
    if (politique == SCHED_OTHER ? prio != 0 : prio < 1 || prio > 99) return -EINVAL;
    if (cur->euid && (cur->euid != p->uid && cur->euid != p->euid)) return -EPERM;
    if (cur->euid && politique != SCHED_OTHER) return -EPERM;
    int avant = chef(p)->politique;
    for (int i = 0; i < NFIL; i++) if (fils[i].etat != F_LIBRE && fils[i].p == p) fils[i].politique = politique, fils[i].prio = prio;
    return change_politique ? avant : 0;
}
static struct proc *cherche(u64 pid)
{
    for (int i = 0; i < NPROC; i++) if (procs[i].etat != LIBRE && procs[i].pid == (pid ? (int)pid : cur->pid)) return &procs[i];
    return NULL;
}
long temps_appel(long n, u64 a, u64 b, u64 d)
{
    switch (n) {
    case SYS_timer_create: {
        struct sigevent e = { SIGEV_SIGNAL, SIGALRM, { 0 }, 0, 0 };
        if (a > 1) return -EINVAL;
        if (b && copyin(&e, b, sizeof e)) return -EFAULT;
        if (e.sigev_notify != SIGEV_NONE && (e.sigev_notify != SIGEV_SIGNAL || e.sigev_signo < 1 || e.sigev_signo >= NSIG)) return -EINVAL;
        for (int i = 0; i < TIMER_MAX; i++) if (!cur->minuteurs[i].pris) {
            struct minuteur *m = &cur->minuteurs[i];
            memset(m, 0, sizeof *m);
            m->pris = 1; m->clock = (int)a; m->notifie = e.sigev_notify; m->signo = e.sigev_signo;
            if (b) m->valeur = e.sigev_value; else m->valeur.sival_int = i;
            return copyout(d, &i, sizeof i);
        }
        return -EAGAIN;
    }
    case SYS_timer_settime: {
        /* a : numero | drapeaux << 32 */
        struct minuteur *m = minuteur((u32)a); struct itimerspec v, o;
        if (!m) return -EINVAL;
        if (copyin(&v, b, sizeof v)) return -EFAULT;
        if (!delai_valide(&v.it_value) || !delai_valide(&v.it_interval)) return -EINVAL;
        lit_minuteur(m, &o);
        if (d && copyout(d, &o, sizeof o)) return -EFAULT;
        m->fin = 0; m->perdus = 0; m->absolu = m->clock == 0 && ((a >> 32) & TIMER_ABSTIME); m->periode = en_tics(&v.it_interval);
        if (v.it_value.tv_sec || v.it_value.tv_nsec) {
            u64 dans = en_tics(&v.it_value);
            if ((a >> 32) & TIMER_ABSTIME) {
                u64 ici = (m->clock == 0 ? (u64)heure_boot * HZ + heure_frac : 0) + tics;
                dans = dans > ici ? dans - ici : 0;
            }
            m->fin = tics + (dans ? dans : 1);
        }
        return 0;
    }
    case SYS_timer_gettime: {
        struct minuteur *m = minuteur(a); struct itimerspec v;
        if (!m) return -EINVAL;
        lit_minuteur(m, &v);
        return copyout(b, &v, sizeof v);
    }
    case SYS_timer_getoverrun: { struct minuteur *m = minuteur(a); return m ? m->perdus : -EINVAL; }
    case SYS_timer_delete: { struct minuteur *m = minuteur(a); if (!m) return -EINVAL; m->pris = 0; return 0; }
    case SYS_sigaltstack: {
        stack_t nouvelle, avant = moi->pile_sig;
        u64 sp = moi->tf->rsp, base = (u64)avant.ss_sp;
        int dessus = !(avant.ss_flags & SS_DISABLE) && avant.ss_size && sp > base && sp <= base + avant.ss_size;
        if (!avant.ss_size) avant.ss_flags = SS_DISABLE;
        if (dessus) avant.ss_flags = SS_ONSTACK;
        if (a) {
            if (copyin(&nouvelle, a, sizeof nouvelle)) return -EFAULT;
            if (dessus) return -EPERM;
            if (nouvelle.ss_flags & ~SS_DISABLE) return -EINVAL;
            if (!(nouvelle.ss_flags & SS_DISABLE) && nouvelle.ss_size < MINSIGSTKSZ) return -ENOMEM;
            if (nouvelle.ss_flags & SS_DISABLE) memset(&nouvelle, 0, sizeof nouvelle), nouvelle.ss_flags = SS_DISABLE;
            moi->pile_sig = nouvelle;
        }
        return b ? copyout(b, &avant, sizeof avant) : 0;
    }
    case SYS_sigtimedwait: {
        u64 set, fin = 0; struct timespec t = { 0, 0 };
        if (copyin(&set, a, 8)) return -EFAULT;
        set &= ~(BIT(SIGKILL) | BIT(SIGSTOP));
        if (d) {
            if (copyin(&t, d, sizeof t)) return -EFAULT;
            if (!delai_valide(&t)) return -EINVAL;
            fin = tics + en_tics(&t);
        }
        for (;;) {
            u64 la = (moi->pending | cur->pending) & set;
            if (la) {
                siginfo_t i; int s = signal_prend(moi, __builtin_ctzl(la) + 1, &i);
                moi->attendu = 0;
                if (b && copyout(b, &i, sizeof i)) return -EFAULT;
                return s;
            }
            if (d && tics >= fin) { moi->attendu = 0; return -EAGAIN; }
            moi->attendu = set; moi->reveil = fin;
            int coupe = dormir(&moi->reveil);
            moi->reveil = 0;
            if (coupe && !((moi->pending | cur->pending) & set)) { moi->attendu = 0; return -EINTR; }
        }
    }
    case SYS_sigqueue: {
        siginfo_t i;
        if (b >= NSIG) return -EINVAL;
        if (copyin(&i, d, sizeof i)) return -EFAULT;
        struct proc *p = cherche(a);
        if (!a || !p) return -ESRCH;
        if (cur->euid && cur->uid != p->uid && cur->euid != p->uid && cur->uid != p->suid) return -EPERM;
        i.si_signo = (int)b; if (i.si_code != SI_MESGQ && i.si_code != SI_ASYNCIO) i.si_code = SI_QUEUE; i.si_pid = cur->pid; i.si_uid = cur->uid;
        return b ? signal_info(p, (int)b, &i) : 0;
    }
    case SYS_sched_yield: yield(); return 0;
    case SYS_sched_get_priority_max: case SYS_sched_get_priority_min:
        if (a > SCHED_RR) return -EINVAL;
        return a == SCHED_OTHER ? 0 : n == SYS_sched_get_priority_max ? 99 : 1;
    case SYS_sched_getscheduler: { struct proc *p = cherche(a); return p ? chef(p)->politique : -ESRCH; }
    case SYS_sched_getparam: {
        struct proc *p = cherche(a);
        if (!p) return -ESRCH;
        struct sched_param s = { chef(p)->prio };
        return copyout(b, &s, sizeof s);
    }
    case SYS_sched_setparam: case SYS_sched_setscheduler: {
        struct sched_param s; int pose = n == SYS_sched_setscheduler;
        if (copyin(&s, pose ? d : b, sizeof s)) return -EFAULT;
        long r = regle(a, pose ? (int)b : 0, s.sched_priority, pose);
        if (r >= 0) yield();
        return r;
    }
    case SYS_sched_rr_get_interval: {
        if (!cherche(a)) return -ESRCH;
        struct timespec t = en_temps(1);
        return copyout(b, &t, sizeof t);
    }
    }
    return -ENOSYS;
}

/* l'heure a ete changee de d tics : les echeances absolues en temps reel suivent */
void temps_horloge_change(long d)
{
    for (int i = 0; i < NPROC; i++) for (int k = 0; k < TIMER_MAX; k++) {
        struct minuteur *m = &procs[i].minuteurs[k];
        if (procs[i].etat == LIBRE || !m->pris || !m->absolu || !m->fin) continue;
        long reste = (long)(m->fin - tics) - d;
        m->fin = tics + (reste > 0 ? reste : 1);
    }
}
