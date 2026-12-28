/* la page d'entrees-sorties : registres de la MMU, console KL11, horloge KW11, disque RK11 */
#include "pdp11.h"

static u16 *mmreg(u32 pa) {
    u32 o = pa;
    static const struct { u32 base; int mode; int isdr; } t[] = {
        {0772200,1,1},{0772240,1,0},{0772300,0,1},{0772340,0,0},{0777600,3,1},{0777640,3,0} };
    for (int i = 0; i < 6; i++) {
        u32 b = t[i].base;
        for (u32 off = 0; off < 2; off++) {            /* espace I (0) puis D (020) */
            u32 bb = b + off * 020;
            if (o >= bb && o < bb + 020) return (t[i].isdr ? (off ? &pdrd[t[i].mode][(o - bb) >> 1] : &pdr[t[i].mode][(o - bb) >> 1]) : (off ? &pard[t[i].mode][(o - bb) >> 1] : &par[t[i].mode][(o - bb) >> 1]));
        }
    }
    return NULL;
}
u16 io_read(u32 pa) {
    u32 o = pa & 0777777;
    u16 *m = mmreg(o); if (m) return *m;
    if (o >= 0777740 && o <= 0777752) return 0;     /* cache, hit/miss, maintenance : absents mais sans erreur */
    switch (o) {
    case 0777560: return rcsr; case 0777562: { u16 v = rbuf; rcsr &= ~0x80; return v; }
    case 0777564: return xcsr; case 0777566: return 0;
    case 0777546: return lks;
    case 0777400: return rk_ds; case 0777402: return rk_er;
    case 0777404: return rk_cs; case 0777406: return rk_wc; case 0777410: return rk_ba; case 0777412: return rk_da;
    case 0777414: return 0; case 0777416: return 0;
    case 0772516: return sr3; case 0777572: return sr0; case 0777574: return 0; case 0777576: return sr2;
    case 0777776: return psw; case 0777774: return 0377; case 0777766: return 0;
    case 0777570: return 0;      /* registre de commutateurs */
    case 0777772: return 0; case 0777770: return 0;
    }
    buserr(); return 0;
}
void io_write(u32 pa, u16 v, int byte) {
    u32 o = pa & 0777777;
    if (o >= 0777740 && o <= 0777752) return;
    u16 *m = mmreg(o & ~1u);
    if (m) { if (byte) { if (o & 1) *m = (*m & 0xff) | (v << 8); else *m = (*m & 0xff00) | (v & 0xff); } else *m = v; return; }
    switch (o & ~1u) {
    case 0777560: rcsr = (rcsr & ~0x40) | (v & 0x40); if ((rcsr & 0xc0) == 0xc0) rx_pend = 1; return;
    case 0777564: { int was = xcsr & 0x40; xcsr = (xcsr & ~0x40) | (v & 0x40); if (!was && (v & 0x40) && (xcsr & 0x80)) tx_pend = 1; return; }
    case 0777566: { char c = v & 0x7f; if (c != 0) { if (write(1, &c, 1) < 0) {} } if (xcsr & 0x40) tx_pend = 1; return; }
    case 0777546: lks = (lks & 0x80) | (v & 0x40); if (!(v & 0x80)) lks &= ~0x80; return;
    case 0777404:
        rk_cs = (rk_cs & ~0x107e) | (v & 0x107e); if (byte && (o & 1)) {}
        if (v & 1) disk_go();
        return;
    case 0777406: rk_wc = v; return; case 0777410: rk_ba = v; return; case 0777412: rk_da = v; return;
    case 0777572: sr0 = (sr0 & 0xe000 & ~(v & 0xe000)) ? sr0 : 0, sr0 = (v & 0xf3ff); return;
    case 0772516: sr3 = v & 7; return;
    case 0777776: setpsw(v); return;
    case 0777774: case 0777766: case 0777414: case 0777416: case 0777570: case 0777772: case 0777770: case 0777574: case 0777576: case 0777562: case 0777400: case 0777402: return;
    }
    buserr();
}
