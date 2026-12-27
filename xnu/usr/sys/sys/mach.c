/* Traps Mach, version tres reduite : des « ports » qui recoivent des messages
   de 64 octets. Pas de droits, pas d'attente : la reception vide echoue. */
#include "k.h"

#define NPORT 32
#define NMSG  8
#define TMSG  64
static struct port { int pid; u32 lu, ecrit; char file[NMSG][TMSG]; } ports[NPORT];

static int vivant(int pid)
{
    for (int i = 0; i < NPROC; i++)
        if ((procs[i].etat == VIVANT || procs[i].etat == ARRETE) && procs[i].pid == pid) return 1;
    return 0;
}
static long reply_port(void)
{
    for (int i = 1; i < NPORT; i++)
        if (!ports[i].pid || !vivant(ports[i].pid)) {    /* libre a la mort du proprietaire */
            ports[i].pid = cur->pid;
            ports[i].lu = ports[i].ecrit = 0;
            return i;
        }
    return 0;                                            /* MACH_PORT_NULL */
}
/* message(adresse, option, port) : option 1 = envoyer, 2 = recevoir */
static long message(u64 adresse, long option, long p)
{
    if (p < 1 || p >= NPORT || !ports[p].pid) return 0x10000003;   /* destination invalide */
    struct port *q = &ports[p];
    if (option == 1) {
        if (q->ecrit - q->lu >= NMSG) return 0x10000004;            /* file pleine */
        if (copyin(q->file[q->ecrit % NMSG], adresse, TMSG)) return 4;
        q->ecrit++;
        return 0;
    }
    if (option != 2 || q->pid != cur->pid) return 4;                /* KERN_INVALID_ARGUMENT */
    if (q->lu == q->ecrit) return 0x10004003;                       /* rien a recevoir */
    if (copyout(adresse, q->file[q->lu % NMSG], TMSG)) return 4;
    q->lu++;
    return 0;
}
long trap_mach(struct cadre *c, long n)
{
    switch (n) {
    case 26: return reply_port();                     /* mach_reply_port */
    case 27: return 0x200 + moi->tid;                 /* thread_self_trap */
    case 28: return 0x100 + cur->pid;                 /* task_self_trap */
    case 31: return message(c->rdi, c->rsi, c->rdx);  /* mach_msg_trap, arguments reduits */
    }
    return 4;
}
