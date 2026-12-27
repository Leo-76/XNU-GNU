/* traps Mach (classe 1), version tres reduite : un message envoye a son propre port */
#include "libc.h"
static long trap(long n, long a, long b, long c) { long s; int r; return __xnu(CODE(CLASSE_MACH, n), a, b, c, 0, 0, &s, &r); }
int main(void)
{
    char envoi[64] = "bonjour par mach_msg", recu[64] = "";
    long port = trap(26, 0, 0, 0);
    printf("task_self   = 0x%lx\n", trap(28, 0, 0, 0));
    printf("thread_self = 0x%lx\n", trap(27, 0, 0, 0));
    printf("reply_port  = %ld\n", port);
    if (trap(31, (long)envoi, 1, port) || trap(31, (long)recu, 2, port)) { puts_("mach_msg : echec"); return 1; }
    printf("message recu : %s\n", recu);
    return 0;
}
