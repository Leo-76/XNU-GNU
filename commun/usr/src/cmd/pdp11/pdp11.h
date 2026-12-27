/* Emulateur PDP-11/45 capable de demarrer UNIX V6 sur un disque RK05.
   Code de l'utilisateur (PDP11-V6/pdp11.c), decoupe un fichier par element et porte sur ce noyau. */
#ifndef PDP11_H
#define PDP11_H
#include <setjmp.h>
#include <stdint.h>
#ifdef SUR_HOTE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#else
#include "libc.h"
#endif

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int16_t s16; typedef int32_t s32;
#define KER 0
#define SUP 1
#define USR 3
#define IOBASE 0x3E000u           /* 0760000 : debut de la page d'E/S */
#define RK_MAX (4872 * 512)       /* un disque RK05 entier, zone d'echange comprise */
#define CM() (psw >> 14)
#define PM() ((psw >> 12) & 3)

/* etat.c */
extern u16 R[8], stk[4], psw, sr0, sr2, sr3, sv[8];
extern u8 mem[IOBASE], rk05[RK_MAX];
extern u16 par[4][8], pdr[4][8], pard[4][8], pdrd[4][8];
extern int ifetch, halted, waiting, pswwr;
extern jmp_buf jb;
extern u16 rcsr, rbuf, xcsr, lks, rk_cs, rk_wc, rk_ba, rk_da, rk_er, rk_ds;
extern int rx_pend, tx_pend, kw_pend, rk_pend, rk_wait;
void setpsw(u16 v);
void trap(int vec, int restore) __attribute__((noreturn));
void buserr(void) __attribute__((noreturn));
/* mmu.c */
extern u32 lastva;
u32 xlate(u16 va, int mode, int wr);
u16 rdv(u16 va, int mode); void wrv(u16 va, u16 v, int mode);
u8 rdvb(u16 va, int mode); void wrvb(u16 va, u8 v, int mode);
/* es.c, disque.c */
u16 io_read(u32 pa); void io_write(u32 pa, u16 v, int byte);
void disk_go(void);
/* cpu.c */
int run_one(void); void takevec(int vec); int pending_level(int *vec);
/* console.c : ce qui depend du systeme porteur */
void console_brute(int oui); void quitter(void) __attribute__((noreturn)); void lit_clavier(void);
long long nanosecondes(void); void attendre_un_peu(void);
#endif
