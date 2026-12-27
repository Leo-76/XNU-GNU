/* ce que l'emulateur demande au systeme qui le porte : le noyau du projet, ou macOS/Linux
   (ce second cas sert a compiler les programmes V7 et a mettre au point) */
#ifndef HOTE_H
#define HOTE_H
#include <setjmp.h>
#ifdef SUR_HOTE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/times.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>
#else
#include "libc.h"
#include <stdint.h>
typedef void (*traitant)(int);
int fstat(int, struct stat *); long lseek(int, long, int); int access(const char *, int); int dup(int); int getppid(void);
unsigned alarm(unsigned); int pause(void); int umask(int); int times(struct tms *); unsigned sleep(unsigned); int isatty(int);
char *strcpy(char *, const char *); char *strcat(char *, const char *); char *strsep(char **, const char *);
typedef unsigned char uint8_t_; 
#endif
typedef void (*gere)(int);
void pose_signal(int sig, gere h);
int attend(int *statut);
int fichier_temporaire(void);
int parcourt_dossier(const char *p, void (*f)(unsigned long ino, const char *nom));
unsigned maintenant(void);
#endif
