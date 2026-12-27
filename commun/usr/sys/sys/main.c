/* Initialisation : memoire, interruptions, horloge, systeme de fichiers, premier processus */
#include "k.h"
#include "nom.h"
int silence;
u64 tics, heure_frac; time_t heure_boot;
extern u64 vecteurs[]; extern char fin_noyau[];
struct binaire { const char *nom; const u8 *debut, *fin; };
extern const struct binaire binaires[];

struct tss { u32 r0; u64 rsp[3]; u64 r1; u64 ist[7]; u64 r2; u16 r3, iomap; } __attribute__((packed));
static struct tss tss;
static u64 gdt[7] = { 0, 0x00AF9A000000FFFF, 0x00CF92000000FFFF, 0x00AFFA000000FFFF, 0x00CFF2000000FFFF, 0, 0 };
struct porte { u16 bas, sel; u8 ist, type; u16 milieu; u32 haut, zero; };
static struct porte idt[256];
u64 pile_noyau;
void tss_pile(u64 sp) { tss.rsp[0] = sp; pile_noyau = sp; }
void entree_syscall(void);
static void msr(u32 n, u64 v) { __asm__ volatile("wrmsr" :: "c"(n), "a"((u32)v), "d"((u32)(v >> 32))); }
static void syscall_init(void)
{
    u32 bas, haut;
    __asm__ volatile("rdmsr" : "=a"(bas), "=d"(haut) : "c"(0xC0000080));
    msr(0xC0000080, ((u64)haut << 32 | bas) | 1);            /* EFER.SCE */
    msr(0xC0000081, 0x0008UL << 32);                          /* STAR : segments noyau */
    msr(0xC0000082, (u64)entree_syscall);
    msr(0xC0000084, 0x40700);                                 /* coupe IF, TF, DF, AC */
}

static void porte(int n, u64 h, int dpl)
{
    idt[n] = (struct porte){ h & 0xFFFF, 0x08, 0, 0x8E | (dpl << 5), (h >> 16) & 0xFFFF, h >> 32, 0 };
}
static void tables_init(void)
{
    u64 b = (u64)&tss;
    tss.iomap = sizeof tss;
    gdt[5] = (sizeof tss - 1) | ((b & 0xFFFFFF) << 16) | (0x89UL << 40) | (((b >> 24) & 0xFF) << 56);
    gdt[6] = b >> 32;
    struct { u16 l; u64 a; } __attribute__((packed)) g = { sizeof gdt - 1, (u64)gdt }, i = { sizeof idt - 1, (u64)idt };
    for (int n = 0; n < 48; n++) porte(n, vecteurs[n], 0);
    __asm__ volatile("lgdt %0; lidt %1; ltr %w2" :: "m"(g), "m"(i), "r"((u16)0x28));
    syscall_init();
}
static void pic_pit_init(void)
{
    outb(0x20, 0x11); outb(0xA0, 0x11); outb(0x21, 32); outb(0xA1, 40);
    outb(0x21, 4); outb(0xA1, 2); outb(0x21, 1); outb(0xA1, 1);
    outb(0x21, ~0x13); outb(0xA1, 0xFF);                 /* IRQ 0 (horloge), 1 (clavier), 4 (serie) */
    u16 d = 1193182 / HZ;
    outb(0x43, 0x36); outb(0x40, d & 255); outb(0x40, d >> 8);
    /* Un octet arrive avant ce point (relachement d'Entree apres le menu) resterait dans le
       controleur, qui ne signalerait plus aucune touche : on vide les tampons. */
    clavier_irq(); serie_irq();
}
static u8 cmos(u8 r) { outb(0x70, r); return inb(0x71); }
static int bcd(u8 v) { return (v >> 4) * 10 + (v & 15); }
time_t horloge_rtc(void)
{
    while (cmos(10) & 0x80) { }
    int s = bcd(cmos(0)), mi = bcd(cmos(2)), h = bcd(cmos(4)), j = bcd(cmos(7)), mo = bcd(cmos(8)), a = 2000 + bcd(cmos(9));
    /* jours depuis 1970 (calendrier gregorien) */
    int y = a - (mo <= 2), era = y / 400, yoe = y - era * 400;
    int doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + j - 1;
    long jours = era * 146097L + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    return jours * 86400 + h * 3600 + mi * 60 + s;
}

void trap(struct cadre *c)
{
    int user = (c->cs & 3) == 3;
    if (c->vec == 128) syscall(c);
    else if (c->vec >= 32) {
        if (c->vec >= 40) outb(0xA0, 0x20);
        outb(0x20, 0x20);
        if (c->vec == 32) {
            tics++;
            if (cur) { if (user) cur->utime++; else cur->stime++; moi->temps++; }
            for (int i = 0; i < NPROC; i++) {
                struct proc *p = &procs[i];
                if (p->etat == LIBRE) continue;
                if (p->alarme && tics >= p->alarme) { p->alarme = 0; signal_envoie(p, SIGALRM); }
                temps_tic(p);
            }
            for (int i = 0; i < NFIL; i++) {
                struct fil *f = &fils[i];
                if (f->etat == F_DORT && f->reveil && tics >= f->reveil) f->etat = F_PRET, f->canal = NULL;
            }
            serie_irq();
            if (tics % (HZ / 10) == 0) tty_minuteur();
        } else if (c->vec == 33) clavier_irq();
        else if (c->vec == 36) serie_irq();
        if (user) {
            moi->tf = c;
            if (c->vec == 32) preempte();
            signaux_livre(c, -1);
        }
    } else if (user) {
        /* faute du programme : transformee en signal */
        int s = c->vec == 0 || c->vec == 16 || c->vec == 19 ? SIGFPE : c->vec == 6 ? SIGILL : c->vec == 3 || c->vec == 1 ? SIGTRAP : SIGSEGV;
        moi->tf = c;
        if (c->vec == 14) {             /* page absente d'un fichier projete : la charger, ou SIGBUS */
            u64 cr2; __asm__ volatile("mov %%cr2,%0" : "=r"(cr2));
            int r = faute_page(cr2, (c->err & 2) != 0);
            if (r == 1) return;
            if (r < 0) s = SIGBUS;
        }
        if (cur->act[s].sa_handler == SIG_IGN || (moi->bloques & BIT(s))) proc_exit(s);
        moi->pending |= BIT(s);
        signaux_livre(c, -1);
    } else {
        u64 cr2; __asm__ volatile("mov %%cr2,%0" : "=r"(cr2));
        kprintf("\nexception %u rip=%x cr2=%x err=%x\n", c->vec, c->rip, cr2, c->err);
        panique("faute en mode noyau");
    }
}

/* les racines V6 et V7 : une suite de (taille, mode, longueur du nom, nom, contenu), alignes sur 4 */
extern const u8 unix_arc[];
static void installe_unix(void)
{
    for (const u8 *p = unix_arc;;) {
        u32 taille = *(const u32 *)p; u16 mode = *(const u16 *)(p + 4), ln = *(const u16 *)(p + 6);
        if (!mode) return;
        const char *nom = (const char *)p + 8;
        const u8 *donnees = p + 8 + ((ln + 3) & ~3);
        struct inode *ip;
        if (S_ISDIR(mode)) {
            if (fs_mkdir(nom, mode & 07777) || namei(nom, &ip)) panique("installation de V6/V7");
            ip->mode = mode;
        } else if (fs_cree(nom, mode, 0, &ip) || inode_ecrit(ip, donnees, 0, taille) != taille) panique("installation de V6/V7");
        p = donnees + ((taille + 3) & ~3);
    }
}

static void installe(void)
{
    static const char *dirs[] = { "/bin", "/dev", "/tmp", "/etc", "/home", "/home/invite", "/dev/shm", "/dev/mqueue", "/dev/sem", "/var", "/var/log" };
    for (int i = 0; i < 11; i++) fs_mkdir(dirs[i], 0755);
    struct inode *ip;
    namei("/tmp", &ip); ip->mode = S_IFDIR | 01777;
    for (int i = 6; i < 9; i++) { namei(dirs[i], &ip); ip->mode = S_IFDIR | 01777; }
    /* files d'attente de cron : seul root y ecrit, at et crontab sont set-uid */
    static const char *spool[] = { "/var/spool", "/var/spool/cron", "/var/spool/at", "/var/mail" };
    for (int i = 0; i < 4; i++) fs_mkdir(spool[i], i == 1 || i == 2 ? 0700 : 0755);
    namei("/home/invite", &ip); ip->uid = ip->gid = 1000;
    fs_cree("/var/log/messages", S_IFREG | 0622, 0, NULL);
    fs_cree("/dev/console", S_IFCHR | 0666, 1, NULL);
    fs_cree("/dev/tty", S_IFCHR | 0666, 1, NULL);
    fs_cree("/dev/null", S_IFCHR | 0666, 2, NULL);
    fs_cree("/dev/zero", S_IFCHR | 0666, 3, NULL);
    for (const struct binaire *b = binaires; b->nom; b++) {
        char p[PATH_MAX] = "/bin/"; strlcpy(p + 5, b->nom, sizeof p - 5);
        if (fs_cree(p, S_IFREG | 0755, 0, &ip) || inode_ecrit(ip, b->debut, 0, b->fin - b->debut) != b->fin - b->debut)
            panique("installation de /bin");
    }
    installe_unix();
    static const char passwd[] = "root:x:0:0:root:/:/bin/sh\ninvite:x:1000:1000:invite:/home/invite:/bin/sh\n";
    static const char group[] = "root:x:0:root\ninvite:x:1000:\nutilisateurs:x:100:invite\n";
    fs_cree("/etc/passwd", S_IFREG | 0644, 0, &ip); inode_ecrit(ip, passwd, 0, sizeof passwd - 1);
    fs_cree("/etc/group", S_IFREG | 0644, 0, &ip); inode_ecrit(ip, group, 0, sizeof group - 1);
    static const char motd[] = "Bienvenue sur " SYSTEME ". Tapez : aide\n";
    static const char profil[] = "PS1='" INVITE "# '\n";
    fs_cree("/etc/motd", S_IFREG | 0644, 0, &ip); inode_ecrit(ip, motd, 0, sizeof motd - 1);
    fs_cree("/etc/profile", S_IFREG | 0644, 0, &ip); inode_ecrit(ip, profil, 0, sizeof profil - 1);
}

/* options posees par le chargeur sur la ligne de commande Multiboot ; a lire avant l'allocateur */
static int option(u32 magie, const u32 *mbi, const char *mot)
{
    if (magie != 0x2BADB002 || !(mbi[0] & 4)) return 0;
    for (const char *s = (const char *)(u64)mbi[4]; *s; s++) {
        int i = 0;
        while (mot[i] && s[i] == mot[i]) i++;
        if (!mot[i]) return 1;
    }
    return 0;
}

void kmain(u32 magie, const u32 *mbi)
{
    tty_init();
    fpu_init();
    int sans_echec = option(magie, mbi, "sansechec");
    silence = option(magie, mbi, "silence");
    if (option(magie, mbi, "qwerty")) clavier_qwerty();
    if (option(magie, mbi, "serie")) console_serie_seule();
    u64 ram = 64UL << 20;
    if (magie == 0x2BADB002 && (mbi[0] & 1)) ram = 0x100000 + (u64)mbi[2] * 1024;
    if (ram > (1UL << 30)) ram = 1UL << 30;
    mm_init((u64)fin_noyau, ram);
    tables_init(); proc_init();
    heure_boot = horloge_rtc();
    fs_init(); installe(); if (!sans_echec) fs_monte_disque(); pic_pit_init();
    if (!silence) kprintf("[noyau] " NOM_COTE "\n");
    if (!silence && sans_echec) kprintf("[noyau] mode sans echec : pas de disque, pas de /etc/profile\n");
    if (!silence) kprintf("[noyau] " SYSTEME " x86_64 : %u Mo libres, %u processus max\n", pages_libres() / 256, (u64)NPROC);

    struct proc *p = proc_alloue();
    p->pgid = p->sid = p->pid;
    p->cwd = iget(racine); p->umask = 022;
    cur = p;
    moi = fil_alloue(p); moi->tid = p->pid;
    static char *argv[] = { "init", NULL }, *envp[] = { "PATH=/bin", "HOME=/", "LOGNAME=root", "TERM=vt100", NULL, NULL, NULL };
    int n = 4;
    if (sans_echec) envp[n++] = "SANS_ECHEC=1";
    if (option(magie, mbi, "unix6")) envp[n++] = "UNIX=6";
    else if (option(magie, mbi, "unix7")) envp[n++] = "UNIX=7";
    if (exec_noyau("/bin/init", argv, envp)) panique("impossible de lancer /bin/init");
    moi->etat = F_PRET;
    vm_noyau(); cur = NULL; moi = NULL;
    ordonnanceur();
}
