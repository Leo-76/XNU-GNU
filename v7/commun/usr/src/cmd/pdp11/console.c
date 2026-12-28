/* la console de la machine emulee : le terminal du systeme porteur, en mode brut */
#include "pdp11.h"
static struct termios avant;
static int brut;
#ifdef SUR_HOTE
#define LIT_TIO(t) tcgetattr(0, t)
#define POSE_TIO(t) tcsetattr(0, TCSANOW, t)
long long nanosecondes(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000LL + t.tv_nsec; }
void attendre_un_peu(void) { usleep(1000); }
#else
#define LIT_TIO(t) ioctl(0, TCGETS, t)
#define POSE_TIO(t) ioctl(0, TCSETS, t)
long long nanosecondes(void) { struct timespec t; __appel(SYS_clock_gettime, 1, (long)&t, 0, 0, 0); return t.tv_sec * 1000000000LL + t.tv_nsec; }
void attendre_un_peu(void) { struct timespec t = { 0, 1000000 }; nanosleep(&t); }
#endif
void console_brute(int oui)
{
    if (oui && !brut) {
        LIT_TIO(&avant);
        struct termios t = avant;
        t.c_iflag &= ~(ICRNL | INLCR | IXON);
        t.c_lflag &= ~(ICANON | ECHO | ISIG);
        t.c_cc[VMIN] = 0; t.c_cc[VTIME] = 0;
        POSE_TIO(&t); brut = 1;
    } else if (!oui && brut) { POSE_TIO(&avant); brut = 0; }
}
#ifdef SUR_HOTE
const char *image_a_ecrire; long image_taille;   /* preparation du disque : on garde les ecritures */
#endif
void quitter(void)
{
    console_brute(0);
#ifdef SUR_HOTE
    if (image_a_ecrire) { FILE *f = fopen(image_a_ecrire, "wb"); if (!f || fwrite(rk05, 1, image_taille, f) != (size_t)image_taille) exit(1); fclose(f); }
#endif
    static const char fin[] = "\r\n[PDP-11 arrete]\r\n";
    write(1, fin, sizeof fin - 1);
    exit(0);
}
void lit_clavier(void)
{
    char c;
    if (rcsr & 0x80) return;
    if (read(0, &c, 1) == 1) {
        if (c == 5) quitter();                     /* Ctrl-E */
        rbuf = c & 0x7f; rcsr |= 0x80;
        if (rcsr & 0x40) rx_pend = 1;
    }
}
