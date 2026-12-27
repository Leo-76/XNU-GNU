#include "libc.h"
/* seulement ignorer (SIG_IGN) ou rendre le comportement normal (SIG_DFL) */
int signal_mode(int sig, sighandler_t h) { struct sigaction a; memset(&a, 0, sizeof a); a.sa_handler = h; return S(SYS_sigaction, sig, &a, 0); }
