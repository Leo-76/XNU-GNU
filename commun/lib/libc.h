/* La petite bibliotheque des programmes. Les appels passent par appel.h, different sur chaque cote. */
#ifndef LIBC_H
#define LIBC_H
#include "abi.h"
#include "appel.h"
#include <stdarg.h>
#define NULL ((void *)0)
extern int errno;
extern char **environ;
static inline long __rend(long r) { if (r < 0 && r > -4096) { errno = (int)-r; return -1; } return r; }
#define S(n, a, b, c) __rend(__appel(n, (long)(a), (long)(b), (long)(c), 0, 0))

/* un fichier par appel dans sys/ ; fork.c et pipe.c sont propres a chaque cote */
int open(const char *, int, ...); int close(int); long read(int, void *, size_t); long write(int, const void *, size_t);
int fork(void); int pipe(int fd[2]); int execve(const char *, char *const *, char *const *); int wait4(int, int *, int);
int dup2(int, int); int chdir(const char *); char *getcwd(char *, size_t); int stat(const char *, struct stat *);
int lstat(const char *, struct stat *); int mkdir(const char *, int); int rmdir(const char *); int unlink(const char *);
int link(const char *, const char *); int rename(const char *, const char *); int chmod(const char *, int);
int utime(const char *, const struct utimbuf *); int kill(int, int); int getpid(void); int getuid(void); int getgid(void);
int setpgid(int, int); int getpgrp(void); int setsid(void); int ioctl(int, int, void *); int uname(struct utsname *);
int getdents(int, struct dirent *, size_t); int nanosleep(const struct timespec *); void _exit(int) __attribute__((noreturn));
int signal_mode(int sig, sighandler_t h); int procliste(struct procinfo *, int); int arret(void);

/* chaine.c */
size_t strlen(const char *); int strcmp(const char *, const char *); int strncmp(const char *, const char *, size_t);
char *strchr(const char *, int); char *strrchr(const char *, int); char *strstr(const char *, const char *);
void *memcpy(void *, const void *, size_t); void *memset(void *, int, size_t); int atoi(const char *);
/* memoire.c */
void *malloc(size_t); char *strdup(const char *);
/* sortie.c */
int printf(const char *, ...) __attribute__((format(printf, 1, 2)));
int dprintf(int, const char *, ...) __attribute__((format(printf, 2, 3)));
int snprintf(char *, size_t, const char *, ...) __attribute__((format(printf, 3, 4)));
void puts_(const char *); void erreur(const char *qui, const char *quoi);
/* env.c, exec.c */
char *getenv(const char *); int setenv(const char *, const char *); void unsetenv(const char *);
int execvp(const char *, char *const *);
void exit(int) __attribute__((noreturn));
#endif
