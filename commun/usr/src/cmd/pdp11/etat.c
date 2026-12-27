/* l'etat de la machine : registres, memoire, peripheriques */
#include "pdp11.h"
u16 R[8];                         /* R6 = SP du mode courant */
u16 stk[4];                       /* SP des modes non courants */
u16 psw, sr0, sr2, sr3, sv[8];
u8 mem[IOBASE];
u16 par[4][8], pdr[4][8], pard[4][8], pdrd[4][8];
int ifetch, halted, waiting, pswwr;
jmp_buf jb;
u16 rcsr, rbuf, xcsr = 0x80, lks = 0x80;
u16 rk_cs = 0x80, rk_wc, rk_ba, rk_da, rk_er, rk_ds = 0x800;
int rx_pend, tx_pend, kw_pend, rk_pend, rk_wait;

void setpsw(u16 v) { pswwr = 1; stk[psw >> 14] = R[6]; psw = v & 0xf0ff; R[6] = stk[psw >> 14]; }
void trap(int vec, int restore) { longjmp(jb, vec | (restore ? 0x10000 : 0)); }
void buserr(void) { trap(04, 0); }
