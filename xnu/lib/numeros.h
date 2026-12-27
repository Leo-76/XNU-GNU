/* Numeros et errno « facon XNU », partages par le programme et le noyau.
   Classe 1 : traps Mach. Classe 2 : appels BSD (numeros de syscalls.master).
   Classe 3 : appels sans equivalent BSD direct ici (brk, futex, getcwd,
   minuteurs...), qui gardent le numero interne. Cette classe est un choix de
   ce projet : XNU ne fait pas ainsi. Seuls les numeros et la convention
   imitent XNU ; les structures (stat, sigaction...) sont celles de V1. */
#ifndef NUMEROS_H
#define NUMEROS_H
#include "abi.h"
#define CLASSE_MACH 1
#define CLASSE_BSD  2
#define CLASSE_AUTRE 3
#define CODE(classe, n) (((long)(classe) << 24) | (n))

#define TABLE_BSD(X) \
    X(SYS_exit, 1) \
    X(SYS_fork, 2) \
    X(SYS_read, 3) \
    X(SYS_write, 4) \
    X(SYS_open, 5) \
    X(SYS_close, 6) \
    X(SYS_wait4, 7) \
    X(SYS_link, 9) \
    X(SYS_unlink, 10) \
    X(SYS_chdir, 12) \
    X(SYS_fchdir, 13) \
    X(SYS_mknod, 14) \
    X(SYS_chmod, 15) \
    X(SYS_chown, 16) \
    X(SYS_getpid, 20) \
    X(SYS_setuid, 23) \
    X(SYS_getuid, 24) \
    X(SYS_geteuid, 25) \
    X(SYS_access, 33) \
    X(SYS_sync, 36) \
    X(SYS_kill, 37) \
    X(SYS_getppid, 39) \
    X(SYS_dup, 41) \
    X(SYS_pipe, 42) \
    X(SYS_getegid, 43) \
    X(SYS_sigaction, 46) \
    X(SYS_getgid, 47) \
    X(SYS_sigprocmask, 48) \
    X(SYS_sigpending, 52) \
    X(SYS_sigaltstack, 53) \
    X(SYS_ioctl, 54) \
    X(SYS_symlink, 57) \
    X(SYS_readlink, 58) \
    X(SYS_execve, 59) \
    X(SYS_umask, 60) \
    X(SYS_msync, 65) \
    X(SYS_munmap, 73) \
    X(SYS_mprotect, 74) \
    X(SYS_getgroups, 79) \
    X(SYS_setgroups, 80) \
    X(SYS_getpgrp, 81) \
    X(SYS_setpgid, 82) \
    X(SYS_dup2, 90) \
    X(SYS_fcntl, 92) \
    X(SYS_select, 93) \
    X(SYS_setpriority, 96) \
    X(SYS_getpriority, 100) \
    X(SYS_sigsuspend, 111) \
    X(SYS_gettimeofday, 116) \
    X(SYS_fchmod, 124) \
    X(SYS_rename, 128) \
    X(SYS_mkdir, 136) \
    X(SYS_rmdir, 137) \
    X(SYS_setsid, 147) \
    X(SYS_getpgid, 151) \
    X(SYS_pread, 153) \
    X(SYS_pwrite, 154) \
    X(SYS_setgid, 181) \
    X(SYS_sigreturn, 184) \
    X(SYS_stat, 188) \
    X(SYS_fstat, 189) \
    X(SYS_lstat, 190) \
    X(SYS_getrlimit, 194) \
    X(SYS_setrlimit, 195) \
    X(SYS_mmap, 197) \
    X(SYS_lseek, 199) \
    X(SYS_ftruncate, 201) \
    X(SYS_mlock, 203) \
    X(SYS_poll, 230) \
    X(SYS_getsid, 310) \
    X(SYS_lchown, 364) \
    X(SYS_openat, 463) \
    X(SYS_renameat, 465) \
    X(SYS_faccessat, 466) \
    X(SYS_fchmodat, 467) \
    X(SYS_fchownat, 468) \
    X(SYS_fstatat, 469) \
    X(SYS_linkat, 471) \
    X(SYS_unlinkat, 472) \
    X(SYS_readlinkat, 473) \
    X(SYS_symlinkat, 474) \
    X(SYS_mkdirat, 475)

static inline long code_xnu(long interne)
{
    switch (interne) {
#define X(i, n) case i: return CODE(CLASSE_BSD, n);
    TABLE_BSD(X)
#undef X
    }
    return CODE(CLASSE_AUTRE, interne);
}
static inline long numero_interne(long n)
{
    switch (n) {
#define X(i, n) case n: return i;
    TABLE_BSD(X)
#undef X
    }
    return -1;
}

/* errno : les valeurs qui different entre l'interne (celles de Linux) et BSD */
#define TABLE_ERRNO(X) \
    X(EDEADLK, 11) X(EAGAIN, 35) X(EINPROGRESS, 36) X(EMSGSIZE, 40) X(ENOTSUP, 45) \
    X(ETIMEDOUT, 60) X(ELOOP, 62) X(ENAMETOOLONG, 63) X(ENOTEMPTY, 66) X(ENOLCK, 77) \
    X(ENOSYS, 78) X(EOVERFLOW, 84) X(ECANCELED, 89) X(ENOMSG, 91) X(EILSEQ, 92) \
    X(EBADMSG, 94) X(ENOTRECOVERABLE, 104) X(EOWNERDEAD, 105)
static inline long errno_bsd(long e)
{
    switch (e) {
#define X(i, b) case i: return b;
    TABLE_ERRNO(X)
#undef X
    }
    return e;
}
static inline long errno_interne(long e)
{
    switch (e) {
#define X(i, b) case b: return i;
    TABLE_ERRNO(X)
#undef X
    }
    return e;
}
#endif
