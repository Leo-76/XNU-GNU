/* Terminal unique : liaison serie + ecran VGA + clavier PS/2, discipline de ligne termios */
#include "k.h"
#include "claviers.h"
#define COM 0x3F8
#define TAILLE 1024
#define FIN 0x100                       /* marque Ctrl-D dans le tampon */
static struct termios tio;
static u16 pret[TAILLE]; static u32 lu, ecrit;
static char ligne[256]; static u32 nl;
static int fg, session, suspendu;
static u64 dernier_octet;
static struct winsize taille_ecran = { 25, 80, 0, 0 };
#define EST(c, i) ((c) && (c) == tio.c_cc[i])       /* 0 = _POSIX_VDISABLE */

/* Ecran VGA : assez des suites de commande VT100/ANSI pour un editeur plein ecran */
#define LIGNES 25
#define COLS 80
static volatile u16 *const vga = (volatile u16 *)0xB8000;
static int cx, cy, etat, np, prive, haut, bas = LIGNES - 1, sx, sy, gras, inverse, souligne, encre = 7, fond;
static int par[8];
static u8 taquets[COLS];
static int graphique;
static u8 trait(u8 c)
{
    static const char de[] = "`afgjklmnoqstuvwx~+,-.0h";
    static const u8 vers[] = { 4, 0xB1, 0xF8, 0xF1, 0xD9, 0xBF, 0xDA, 0xC0, 0xC5, 0xC4, 0xC4, 0x5F, 0xC3, 0xB4, 0xC1, 0xC2, 0xB3, 0xFA, 26, 27, 24, 25, 0xDB, 0xB0 };
    for (int i = 0; de[i]; i++) if (de[i] == c) return vers[i];
    return c;
}
static u16 blanc(void) { return (fond << 12) | (encre << 8) | ' '; }
static void vide(int de, int a) { for (int i = de; i < a; i++) vga[i] = blanc(); }
/* decale les lignes de..bas de n vers le haut (n > 0) ou vers le bas */
static void defile(int de, int n)
{
    int h = bas - de + 1;
    if (n > h) n = h;
    if (n < -h) n = -h;
    if (n > 0) {
        for (int i = de * COLS; i < (bas + 1 - n) * COLS; i++) vga[i] = vga[i + n * COLS];
        vide((bas + 1 - n) * COLS, (bas + 1) * COLS);
    } else if (n < 0) {
        for (int i = (bas + 1) * COLS - 1; i >= (de - n) * COLS; i--) vga[i] = vga[i + n * COLS];
        vide(de * COLS, (de - n) * COLS);
    }
}
static void curseur(void)
{
    u16 p = cy * COLS + (cx < COLS ? cx : COLS - 1);
    outb(0x3D4, 14); outb(0x3D5, p >> 8); outb(0x3D4, 15); outb(0x3D5, p & 255);
}
static void descend(void) { if (cy == bas) defile(haut, 1); else if (cy < LIGNES - 1) cy++; }
static int borne(int v, int max) { return v < 0 ? 0 : v > max ? max : v; }
static void vga_raz(void)
{
    haut = 0; bas = LIGNES - 1; gras = inverse = souligne = fond = graphique = 0; encre = 7; cx = cy = etat = 0;
    for (int i = 0; i < COLS; i++) taquets[i] = i && !(i % 8);
    vide(0, COLS * LIGNES);
}
static void attributs(void)
{
    static const u8 couleur[8] = { 0, 4, 2, 6, 1, 5, 3, 7 };     /* ordre ANSI -> ordre VGA */
    for (int i = 0; i < (np ? np : 1); i++) {
        int v = par[i];
        if (!v) gras = inverse = souligne = fond = 0, encre = 7;
        else if (v == 1) gras = 1;
        else if (v == 4) souligne = 1;
        else if (v == 7) inverse = 1;
        else if (v == 22) gras = 0;
        else if (v == 24) souligne = 0;
        else if (v == 27) inverse = 0;
        else if (v >= 30 && v <= 37) encre = couleur[v - 30];
        else if (v == 39) encre = 7;
        else if (v >= 40 && v <= 47) fond = couleur[v - 40];
        else if (v == 49) fond = 0;
    }
}
static void commande(u8 c)
{
    int n = par[0] ? par[0] : 1, pos = cy * COLS + (cx < COLS ? cx : COLS - 1), fin = (cy + 1) * COLS;
    if (n > 2000) n = 2000;
    if (prive) return;                                   /* ?25h, ?1049h... sans effet */
    switch (c) {
    case 'A': cy = borne(cy - n, LIGNES - 1); break;
    case 'B': cy = borne(cy + n, LIGNES - 1); break;
    case 'C': cx = borne(cx + n, COLS - 1); break;
    case 'D': cx = borne(cx - n, COLS - 1); break;
    case 'G': cx = borne(n - 1, COLS - 1); break;
    case 'd': cy = borne(n - 1, LIGNES - 1); break;
    case 'H': case 'f': cy = borne(n - 1, LIGNES - 1); cx = borne((par[1] ? par[1] : 1) - 1, COLS - 1); break;
    case 'J': if (par[0] == 0) vide(pos, COLS * LIGNES); else if (par[0] == 1) vide(0, pos + 1); else vide(0, COLS * LIGNES); break;
    case 'K': if (par[0] == 0) vide(pos, fin); else if (par[0] == 1) vide(cy * COLS, pos + 1); else vide(cy * COLS, fin); break;
    case 'L': if (cy >= haut && cy <= bas) defile(cy, -n); break;
    case 'M': if (cy >= haut && cy <= bas) defile(cy, n); break;
    case 'P': if (n > fin - pos) n = fin - pos; for (int i = pos; i < fin - n; i++) vga[i] = vga[i + n]; vide(fin - n, fin); break;
    case '@': if (n > fin - pos) n = fin - pos; for (int i = fin - 1; i >= pos + n; i--) vga[i] = vga[i - n]; vide(pos, pos + n); break;
    case 'S': defile(haut, n); break;
    case 'T': defile(haut, -n); break;
    case 'g': if (par[0] == 3) memset(taquets, 0, sizeof taquets); else if (cx < COLS) taquets[cx] = 0; break;
    case 'm': attributs(); break;
    case 'r': {
        int h = (par[0] ? par[0] : 1) - 1, b = (par[1] ? par[1] : LIGNES) - 1;
        if (h >= 0 && b < LIGNES && h < b) haut = h, bas = b, cx = cy = 0;
        break;
    }
    case 's': sx = cx; sy = cy; break;
    case 'u': cx = sx; cy = sy; break;
    }
}
static void vga_putc(u8 c)
{
    if (etat == 1) {                                     /* apres ESC */
        etat = 0;
        if (c == '[') { etat = 2; np = prive = 0; memset(par, 0, sizeof par); return; }
        if (c == '(' || c == ')') { etat = c == '(' ? 3 : 4; return; }
        if (c == 'D') descend();
        else if (c == 'E') cx = 0, descend();
        else if (c == 'M') { if (cy == haut) defile(haut, -1); else if (cy) cy--; }
        else if (c == 'H') { if (cx < COLS) taquets[cx] = 1; }
        else if (c == '7') sx = cx, sy = cy;
        else if (c == '8') cx = sx, cy = sy;
        else if (c == 'c') vga_raz();
        curseur();
        return;
    }
    if (etat == 2) {
        if (c >= '0' && c <= '9') { if (!np) np = 1; if (np <= 8 && par[np - 1] < 10000) par[np - 1] = par[np - 1] * 10 + c - '0'; }
        else if (c == ';') { if (!np) np = 1; if (np < 8) np++; }
        else if (c == '?' || c == '>' || c == '=') prive = 1;
        else if (c >= '@' && c <= '~') { commande(c); etat = 0; curseur(); }
        else if (c == 27) etat = 1;
        return;
    }
    if (etat == 3 || etat == 4) { if (etat == 3) graphique = c == '0'; etat = 0; return; }
    if (c == 27) { etat = 1; return; }
    if (c == '\n') descend();
    else if (c == '\r') cx = 0;
    else if (c == '\b') { if (cx >= COLS) cx = COLS - 2; else if (cx) cx--; else if (cy) cy--, cx = COLS - 1; }
    else if (c == '\t') { do cx++; while (cx < COLS - 1 && !taquets[cx]); if (cx >= COLS) cx = COLS - 1; }
    else if (c >= 32 && c != 127) {
        if (cx >= COLS) cx = 0, descend();               /* le passage a la ligne attend le caractere suivant */
        int e = encre | (gras ? 8 : 0) | (souligne ? 9 : 0), f = fond;
        if (inverse) { int t = e & 7; e = f; f = t; }
        vga[cy * COLS + cx++] = (f << 12) | (e << 8) | (graphique ? trait(c) : c);
    }
    curseur();
}
/* Port serie absent (pas de COM1 : Parallels, VirtualBox, PC) : toute lecture rend 0xFF, "octet recu" compris */
static int serie, serie_seule;
static void serie_putc(u8 c)
{
    if (!serie) return;
    for (int i = 0; i < 100000 && !(inb(COM + 5) & 0x20); i++) { }
    outb(COM, c);
}
void console_putc(char c)
{
    if (c == '\n') { serie_putc('\r'); if (!serie_seule) vga_putc('\r'); }
    serie_putc(c); if (!serie_seule) vga_putc(c);
}
/* sans port serie, l'ecran reste la console */
void console_serie_seule(void)
{
    if (!serie) return;
    for (const char *s = "Console sur le port serie (115200 bauds)."; *s; s++) vga_putc(*s);
    serie_seule = 1;
}
void tty_init(void)
{
    outb(COM + 1, 0); outb(COM + 3, 0x80); outb(COM, 1); outb(COM + 1, 0);
    outb(COM + 3, 3); outb(COM + 2, 0xC7); outb(COM + 4, 0x0B); outb(COM + 1, 1);
    serie = inb(COM + 5) != 0xFF;
    vga_raz();
    tio.c_iflag = ICRNL; tio.c_oflag = OPOST; tio.c_lflag = ISIG | ICANON | ECHO | ECHOE;
    tio.c_cc[VINTR] = 3; tio.c_cc[VQUIT] = 28; tio.c_cc[VERASE] = 127; tio.c_cc[VKILL] = 21;
    tio.c_cc[VEOF] = 4; tio.c_cc[VSUSP] = 26; tio.c_cc[VMIN] = 1; tio.c_cc[VSTART] = 17; tio.c_cc[VSTOP] = 19;
    tio.c_cflag = CS8 | CREAD | CLOCAL; tio.c_lflag |= ECHOK; tio.c_ispeed = tio.c_ospeed = 115200;
}
static void pousse(u16 c) { if (ecrit - lu < TAILLE) pret[ecrit++ % TAILLE] = c; }
static void echo(u8 c)
{
    if (!(tio.c_lflag & ECHO) && !(c == '\n' && (tio.c_lflag & ECHONL) && (tio.c_lflag & ICANON))) return;
    if (c < 32 && c != '\n' && c != '\t') { console_putc('^'); console_putc(c + 64); }
    else console_putc(c);
}
static void efface_un(void)
{
    nl--;
    if ((tio.c_lflag & ECHO) && (tio.c_lflag & ECHOE)) { console_putc('\b'); console_putc(' '); console_putc('\b'); }
}
void tty_recoit(u8 c)
{
    if (tio.c_iflag & ISTRIP) c &= 0x7f;
    if (c == '\r') { if (tio.c_iflag & IGNCR) return; if (tio.c_iflag & ICRNL) c = '\n'; }
    else if (c == '\n' && (tio.c_iflag & INLCR)) c = '\r';
    if (tio.c_iflag & IXON) {
        if (c && c == tio.c_cc[VSTOP]) { suspendu = 1; return; }
        if (c && c == tio.c_cc[VSTART]) { suspendu = 0; reveiller(&suspendu); return; }
    }
    if (tio.c_lflag & ISIG) {
        int s = EST(c, VINTR) ? SIGINT : EST(c, VQUIT) ? SIGQUIT : EST(c, VSUSP) ? SIGTSTP : 0;
        if (s) { if (!(tio.c_lflag & NOFLSH)) nl = 0, lu = ecrit; echo(c); echo('\n'); if (fg) signal_groupe(fg, s); return; }
    }
    if (!(tio.c_lflag & ICANON)) { pousse(c); echo(c); dernier_octet = tics; reveiller(pret); return; }
    if (EST(c, VERASE) || c == '\b') { if (nl) efface_un(); return; }
    if (EST(c, VKILL)) { while (nl) efface_un(); return; }
    if (EST(c, VEOF)) {
        for (u32 i = 0; i < nl; i++) pousse((u8)ligne[i]);
        if (!nl) pousse(FIN);
        nl = 0; reveiller(pret); return;
    }
    echo(c);
    if (c == '\n' || EST(c, VEOL)) {
        for (u32 i = 0; i < nl; i++) pousse((u8)ligne[i]);
        pousse(c); nl = 0; reveiller(pret);
    } else if (nl < sizeof ligne) ligne[nl++] = c;
}
void serie_irq(void) { while (serie && (inb(COM + 5) & 1)) tty_recoit(inb(COM)); }

static int azerty = 1;
void clavier_qwerty(void) { azerty = 0; }
int tty_pret(void) { return lu != ecrit; }
static void touche(u8 sc)
{
    static int maj, ctrl, e0, altgr, caps;
    if (sc == 0xE0) { e0 = 1; return; }
    int rel = sc & 0x80; sc &= 0x7F;
    int etendu = e0; e0 = 0;
    if (sc == 0x38) { altgr = !rel; return; }
    if (sc == 0x1D) { ctrl = !rel; return; }
    if (etendu) {                               /* fleches : memes suites qu'un terminal VT100 */
        int f = sc == 0x48 ? 'A' : sc == 0x50 ? 'B' : sc == 0x4D ? 'C' : sc == 0x4B ? 'D' : sc == 0x47 ? 'H' : sc == 0x4F ? 'F' : 0;
        int g = sc == 0x52 ? '2' : sc == 0x53 ? '3' : sc == 0x49 ? '5' : sc == 0x51 ? '6' : 0;     /* inser, suppr, page */
        if ((f || g) && !rel) { tty_recoit(27); tty_recoit('['); tty_recoit(f ? f : g); if (g) tty_recoit('~'); }
        return;
    }
    if (sc == 0x2A || sc == 0x36) { maj = !rel; return; }
    if (rel) return;
    if (sc == 0x3A) { caps = !caps; return; }
    if (sc == 0x57) { azerty = 1; kprintf("\n[clavier AZERTY]\n"); return; }
    if (sc == 0x58) { azerty = 0; kprintf("\n[clavier QWERTY]\n"); return; }
    if (sc >= 0x3B && sc <= 0x44) {          /* F1 a F10, comme un xterm (F11 et F12 : disposition) */
        static const char *const f[] = { "OP", "OQ", "OR", "OS", "[15~", "[17~", "[18~", "[19~", "[20~", "[21~" };
        tty_recoit(27);
        for (const char *p = f[sc - 0x3B]; *p; p++) tty_recoit(*p);
        return;
    }
    if (sc > 0x56) return;
    u8 c;
    if (altgr && azerty) c = kb_az_a[sc];
    else {
        u8 min = azerty ? kb_az_n[sc] : kb_us_n[sc];
        int m = maj ^ (caps && min >= 'a' && min <= 'z');
        c = azerty ? (m ? kb_az_m[sc] : kb_az_n[sc]) : (m ? kb_us_m[sc] : kb_us_n[sc]);
    }
    if (!c) return;
    if (c == 8) c = 127;
    if (ctrl) c &= 31;
    tty_recoit(c);
}
void clavier_irq(void) { while (inb(0x64) & 1) touche(inb(0x60)); }

/* un processus en arriere-plan qui utilise le terminal est arrete */
static int arriere_plan(int sig)
{
    if (cur->sid != session || cur->pgid == fg) return 0;
    if ((moi->bloques & BIT(sig)) || cur->act[sig].sa_handler == SIG_IGN) return sig == SIGTTIN ? -EIO : 0;
    if (groupe_orphelin(cur->pgid, NULL)) return -EIO;
    signal_groupe(cur->pgid, sig);
    return -ERESTART;
}
static u32 copie(u64 buf, u64 i, u64 n)
{
    while (i < n && lu != ecrit) {
        u16 c = pret[lu % TAILLE];
        if (c == FIN) { if (!i) lu++; break; }
        lu++;
        ((char *)buf)[i++] = (char)c;
        if ((tio.c_lflag & ICANON) && (c == '\n' || EST(c, VEOL))) break;
    }
    return (u32)i;
}
/* reveil periodique des lectures temporisees */
void tty_minuteur(void) { reveiller(pret); }
long tty_lit(u64 buf, u64 n, int nonblock)
{
    int r = arriere_plan(SIGTTIN);
    if (r) return r;
    if (!n) return 0;
    int canon = tio.c_lflag & ICANON;
    u64 min = canon ? 1 : tio.c_cc[VMIN], delai = canon ? 0 : tio.c_cc[VTIME] * (HZ / 10);
    if (min > n) min = n;
    u64 debut = tics, i = 0;
    for (;;) {
        int avait = lu != ecrit;
        i = copie(buf, i, n);
        if (canon ? avait : (min ? i >= min : i > 0)) break;
        if (!canon && !min && !delai) break;                       /* MIN=0, TIME=0 */
        if (!canon && delai) {
            if (!min && tics - debut >= delai) break;              /* delai depuis l'appel */
            if (min && i && tics - dernier_octet >= delai) break;  /* delai entre deux octets */
        }
        if (nonblock) return i ? (long)i : -EAGAIN;
        int interrompu = dormir(pret);
        if (interrompu) return i ? (long)i : interrompu;
        if ((r = arriere_plan(SIGTTIN))) return i ? (long)i : r;
    }
    return (long)i;
}
long tty_ecrit(u64 buf, u64 n)
{
    if (tio.c_lflag & TOSTOP) { int r = arriere_plan(SIGTTOU); if (r) return r; }
    while (suspendu) if (dormir(&suspendu)) return -ERESTART;
    for (u64 i = 0; i < n; i++) console_putc(((char *)buf)[i]);
    return (long)n;
}
long tty_ioctl(int req, u64 arg)
{
    i32 g;
    switch (req) {
    case TCGETS: return copyout(arg, &tio, sizeof tio);
    case TCSETS: case TCSETSW: case TCSETSF: {
        int r = arriere_plan(SIGTTOU);
        if (r) return r;
        struct termios t;
        if (copyin(&t, arg, sizeof t)) return -EFAULT;
        tio = t;                                  /* la sortie est deja emise : rien a attendre */
        if (!(tio.c_lflag & ICANON) && nl) {      /* la frappe d'avance devient lisible */
            for (u32 i = 0; i < nl; i++) pousse((u8)ligne[i]);
            nl = 0;
        }
        if (req == TCSETSF) lu = ecrit, nl = 0;
        if (!(tio.c_iflag & IXON)) suspendu = 0, reveiller(&suspendu);
        reveiller(pret);
        return 0;
    }
    case TCFLSH: {
        int r = arriere_plan(SIGTTOU);
        if (r) return r;
        if (arg > TCIOFLUSH) return -EINVAL;
        if (arg != TCOFLUSH) lu = ecrit, nl = 0;
        return 0;
    }
    case TCSBRK: return arriere_plan(SIGTTOU);    /* drain ; pas de "break" sur la console */
    case TCXONC: {
        int r = arriere_plan(SIGTTOU);
        if (r) return r;
        if (arg == TCOOFF) suspendu = 1;
        else if (arg == TCOON) suspendu = 0, reveiller(&suspendu);
        else if (arg == TCIOFF) serie_putc(tio.c_cc[VSTOP]);
        else if (arg == TCION) serie_putc(tio.c_cc[VSTART]);
        else return -EINVAL;
        return 0;
    }
    case TIOCGWINSZ: return copyout(arg, &taille_ecran, sizeof taille_ecran);
    case TIOCSWINSZ: {
        struct winsize w;
        if (copyin(&w, arg, sizeof w)) return -EFAULT;
        int change = w.ws_row != taille_ecran.ws_row || w.ws_col != taille_ecran.ws_col;
        taille_ecran = w;
        if (change && fg) signal_groupe(fg, SIGWINCH);
        return 0;
    }
    case TIOCGPGRP: g = fg; return copyout(arg, &g, 4);
    case TIOCSPGRP: {
        if (copyin(&g, arg, 4)) return -EFAULT;
        int r = session == cur->sid ? arriere_plan(SIGTTOU) : 0;
        if (r) return r;
        if (!session) session = cur->sid;
        if (cur->sid != session) return -ENOTTY;
        int ok = 0;
        for (int i = 0; i < NPROC; i++) ok |= procs[i].etat != LIBRE && procs[i].pgid == g && procs[i].sid == session;
        if (!ok) return -EPERM;
        fg = g; return 0;
    }
    }
    return -EINVAL;
}
void tty_fin_session(int sid)
{
    if (sid != session) return;
    if (fg) signal_groupe(fg, SIGHUP);
    session = fg = 0;
}
