#ifndef K_H
#define K_H
#include "abi.h"

#define NULL ((void *)0)
#define PAGE 4096UL
#define NPROC 64
#define NFIL 128
#define NREGION 128
#define MMAP_BAS  0x48000000UL
#define MMAP_HAUT 0x7f000000UL
#define NRAM 512             /* inodes en memoire */
#define NINODE (NRAM + 256)   /* puis ceux du disque */
#define NFILE 256
#define KPILE 16384
#define TAILLE_MAX (512 * PAGE)   /* plus gros fichier possible */
#define HZ 100
#define USER_BASE 0x40000000UL
#define USER_TOP  0x80000000UL
#define USER_PILE_HAUT 0x7ffff000UL
#define USER_PILE_PAGES 32
#define ERESTART_NOHAND 513      /* relance seulement si aucun gestionnaire ne s'execute */
#define ERESTART 512            /* interne : appel a relancer apres un signal */
#define BIT(s) (1UL << ((s) - 1))

/* cadre sauvegarde a l'entree dans le noyau (voir trap.S) */
struct cadre;
/* crochets de l'ABI, ecrits par chaque cote (kern/appels_systeme.c) */
int  abi_entree(struct cadre *c);            /* 0 : appel traite (trap Mach) */
void abi_sortie(struct cadre *c);            /* convention de retour des erreurs */
u64  abi_relance(u64 numero);                /* numero tel que le programme le met dans rax */
int  abi_tube_valide(u64 adresse);
long abi_tube(struct cadre *c, u64 adresse, int lit, int ecrit);
void abi_fils(struct cadre *c);              /* retour de fork dans l'enfant */
struct cadre {
    u64 r15, r14, r13, r12, r11, r10, r9, r8, rbp, rdi, rsi, rdx, rcx, rbx, rax;
    u64 vec, err, rip, cs, rflags, rsp, ss;
};

struct inode {
    u32 ino, mode, uid, gid, nlink, refs, rdev;
    u64 size; time_t atime, mtime, ctime;
    u64 *pages;                 /* une page de 512 adresses : fichiers de 2 Mo au plus */
    struct pipe *pipe;          /* FIFO ouverte */
    u8 utilise, disque;
};
struct pipe { char *buf; u32 lu, ecrit, lecteurs, ecrivains, ouv_l, ouv_e; u8 utilise; };
/* description de fichier ouvert : partagee par dup et fork (position commune) */
struct file { int refs, flags; struct inode *ip; struct pipe *pipe; u64 off; };

/* un processus : ce que ses fils d'execution partagent */
enum etat { LIBRE, VIVANT, ARRETE, ZOMBIE };
struct region { u64 debut, fin, off; struct inode *ip; u8 prot, max, partage; };
struct proc {
    enum etat etat;
    int pid, ppid, pgid, sid, statut;
    u64 *pml4;
    struct file *fd[OPEN_MAX]; u32 cloexec;
    u32 groupes[NGROUPS_MAX]; int ngroupes;
    struct inode *cwd; struct inode *at_base[2]; const char *at_chemin[2]; int at_n;   /* appels *at */
    u32 umask, uid, euid, suid, gid, egid, sgid;
    u64 brk_debut, brk;
    struct region regions[NREGION];
    struct sigaction act[NSIG]; u64 pending;
    u64 alarme;                 /* en tics ; 0 = aucune */
    siginfo_t info[NSIG];       /* signaux ordinaires en attente */
    siginfo_t file[SIGQUEUE_MAX]; int nfile;    /* signaux temps reel, dans l'ordre */
    struct minuteur { u8 pris, absolu; int clock, notifie, signo, perdus; union sigval valeur; u64 fin, periode; } minuteurs[TIMER_MAX];
    int arret_signale, sig_arret, a_exec;
    u64 utime, stime, cutime, cstime;
    long decal_cpu;                             /* pose par clock_settime */
    char nom[32];               /* dernier programme execute, pour ps */
    int nice;                   /* -20 (favorise) a 19 */
    u64 lim_fichier, lim_fichier_max;   /* RLIMIT_FSIZE, en octets */
};
/* un fil d'execution : ce que l'ordonnanceur choisit */
enum etat_fil { F_LIBRE, F_PRET, F_DORT };
struct fil {
    enum etat_fil etat;
    int tid; struct proc *p;
    u64 ksp; u8 *kpile; struct cadre *tf;
    void *canal; int interrompu;
    u64 reveil;                 /* en tics ; 0 = aucun */
    u64 sommeil;                /* echeance d'un nanosleep a reprendre */
    u64 pending, bloques, masque_sauve; int a_masque_sauve;
    u64 attendu;                /* signaux attendus par sigtimedwait */
    stack_t pile_sig;
    int politique, prio;
    u64 fsbase, temps;
    long decal_temps;
    int passe, tranche;         /* pour nice : tours sautes, tics consommes */
    u8 fpu[512] __attribute__((aligned(16)));   /* registres x87 et SSE (format FXSAVE) */
    struct file *tenu;          /* fichier en cours d'utilisation pendant un appel bloquant */
    u64 robuste;                /* adresse utilisateur de la tete de la liste des mutex robustes */
};

extern struct proc procs[NPROC], *cur;    /* processus courant */
extern struct fil fils[NFIL], *moi;       /* fil courant */
extern int silence;                   /* option du chargeur */
extern u64 tics, heure_frac; extern time_t heure_boot;   /* temps reel = heure_boot*HZ + heure_frac + tics */
void temps_horloge_change(long);

/* lib.c */
void *memcpy(void *, const void *, u64); void *memset(void *, int, u64); void *memmove(void *, const void *, u64);
int memcmp(const void *, const void *, u64);
u64 strlen(const char *); int strcmp(const char *, const char *); void strlcpy(char *, const char *, u64);
void kprintf(const char *, ...); void panique(const char *) __attribute__((noreturn));
static inline void outb(u16 p, u8 v) { __asm__ volatile("outb %0,%1" :: "a"(v), "Nd"(p)); }
static inline u8 inb(u16 p) { u8 v; __asm__ volatile("inb %1,%0" : "=a"(v) : "Nd"(p)); return v; }
static inline void outw(u16 p, u16 v) { __asm__ volatile("outw %0,%1" :: "a"(v), "Nd"(p)); }

/* mm.c */
void mm_init(u64 debut, u64 fin);
void *page_alloc(void); void page_free(void *); u64 pages_libres(void), pages_totales(void);
void page_ref(void *);
int vm_pose(u64 *, u64 va, u64 phys, int prot, int partage); void vm_retire(u64 *, u64 va); void vm_droits(u64 *, u64 va, int prot);
u64 *vm_nouveau(void); void vm_detruit(u64 *); int vm_map(u64 *, u64 va, int ecriture);
int vm_copie(u64 *dst, u64 *src); void vm_active(u64 *); void vm_noyau(void);
u64 vm_phys(u64 *, u64 va, int ecriture);
int copyin(void *, u64 uva, u64 n); int copyout(u64 uva, const void *, u64 n);
int user_ok(u64 uva, u64 n, int ecriture); int copyinstr(char *, u64 uva, u64 max);

/* proc.c */
void proc_init(void); struct proc *proc_alloue(void); void ordonnanceur(void) __attribute__((noreturn));
int groupe_orphelin(int pgid, struct proc *mourant);
void sched(void); void yield(void); void preempte(void); int dormir(void *canal); void reveiller(void *canal);
int sys_fork(void); struct fil *fil_alloue(struct proc *); void fil_libere(struct fil *); void autres_fils_tues(void); int pid_nouveau(void); int reveiller_n(void *canal, int n);
/* mmap.c */
long sys_mmap(u64); long sys_munmap(u64, u64); long sys_mprotect(u64, u64, u64); long sys_msync(u64, u64, u64); long sys_mlock(u64, u64);
void regions_libere(struct proc *); void regions_copie(struct proc *, struct proc *); int faute_page(u64 va, int ecriture);
/* fil.c */
long fil_appel(long n, u64 a, u64 b, u64 d); void msr_fs(u64); void proc_exit(int statut) __attribute__((noreturn)); long sys_wait4(int, u64, int);
void swtch(u64 *ancien, u64 nouveau);

/* menu.c, tty.c */
void console_serie_seule(void); void clavier_qwerty(void); time_t horloge_rtc(void);

/* temps.c */
void temps_tic(struct proc *); long temps_appel(long n, u64 a, u64 b, u64 d);
/* select.c, file.c, tty.c */
long sys_select(u64), sys_poll(u64, u64, i64); struct file *fd_get(int); int tty_pret(void);

/* signal.c */
int signal_info(struct proc *, int, const siginfo_t *); int signal_prend(struct fil *, int, siginfo_t *); void signal_purge(struct proc *, int); int signal_fil(struct fil *, int);
void signal_envoie(struct proc *, int); void signal_fils(struct proc *pere, struct proc *fils, int code, int statut); int signal_groupe(int pgid, int sig); int signal_en_attente(struct fil *);
void signaux_livre(struct cadre *, int appel); void sys_sigreturn(struct cadre *);
long sys_kill(int pid, int sig);

/* fs.c */
void fs_init(void); extern struct inode *racine;
struct inode *iget(struct inode *); void iput(struct inode *);
int namei(const char *, struct inode **); int lnamei(const char *, struct inode **);
extern u8 fpu_neuf[512]; void fpu_init(void);
static inline void fpu_garde(u8 *p) { __asm__ volatile("fxsave64 (%0)" :: "r"(p) : "memory"); }
static inline void fpu_rend(const u8 *p) { __asm__ volatile("fxrstor64 (%0)" :: "r"(p) : "memory"); }
int fs_symlink(const char *contenu, const char *chemin); void robuste_libere(struct fil *); int fs_suit_final(const char *, char *res); int nameiparent(const char *, struct inode **, char *nom);
int dir_cherche(struct inode *, const char *, struct inode **);
int dir_ajoute(struct inode *, const char *, struct inode *); int dir_retire(struct inode *, const char *);
int dir_vide(struct inode *); int permission(struct inode *, int masque); int membre(u32 gid);
struct inode *ialloc(u32 mode, int disque); struct inode *inode_numero(u32);
long inode_lit(struct inode *, void *, u64 off, u64 n); long inode_ecrit(struct inode *, const void *, u64 off, u64 n);
void inode_tronque(struct inode *, u64);
u8 *inode_page(struct inode *, u64 n);     /* page n du contenu, creee au besoin */
int fs_cree(const char *, u32 mode, u32 rdev, struct inode **);
int fs_link(const char *, const char *); int fs_unlink(const char *); int fs_rmdir(const char *);
int fs_mkdir(const char *, u32); int fs_rename(const char *, const char *);
int fs_getcwd(struct inode *, char *, u64);
u32 fs_nb_inodes(void);
time_t maintenant(void);

/* ata.c, disque.c */
u32 ata_init(void); int ata_lit(u32 lba, void *, int n); int ata_ecrit(u32 lba, const void *, int n); void ata_vide_cache(void);
struct inode *disque_monte(void); void disque_sync(void); void disque_inode(struct inode *);
int disque_present(struct inode *, u64 page); int disque_lit(struct inode *, u64 page, void *); int disque_ecrit(struct inode *, u64 page, const void *);
void disque_tronque(struct inode *, u64);
void disque_etat(u64 *blocs, u64 *libres, u64 *inodes, u64 *inodes_libres);
void fs_monte_disque(void);

/* file.c */
long sys_open(const char *, int, u32); long sys_close(int); long sys_read(int, u64, u64); long sys_write(int, u64, u64);
long sys_lseek(int, long, int); long sys_dup(int); long sys_dup2(int, int); long sys_pipe(struct cadre *c, u64);
long sys_fcntl(int, int, long); void file_ferme(struct file *); u32 nb_fichiers(void);

/* verrou.c */
long verrou_fcntl(struct file *, int cmd, u64 uarg);
void verrous_libere(struct inode *, int pid);

/* tty.c */
void tty_init(void); void tty_recoit(u8); long tty_lit(u64, u64, int nonblock); long tty_ecrit(u64, u64);
long tty_ioctl(int, u64); void console_putc(char); void clavier_irq(void); void serie_irq(void);
void tty_fin_session(int sid); void tty_minuteur(void);

/* exec.c */
long sys_execve(const char *, u64 argv, u64 envp);
long exec_noyau(const char *, char *const argv[], char *const envp[]);

/* syscall.c */
void syscall(struct cadre *);
#endif
