/* gestion memoire KT11 : adresse virtuelle -> physique, lectures et ecritures */
#include "pdp11.h"

u32 lastva;
u32 xlate(u16 va, int mode, int wr) { lastva = va;
    if (!(sr0 & 1)) { u32 pa = va; if (pa >= 0160000) pa |= 0600000; return pa; }
    int pg = va >> 13; int useD = !ifetch && (sr3 & (mode == 0 ? 4 : mode == 1 ? 2 : 1)) && !(mode == 0 && va >= 0160000);   /* page 7 noyau : toujours la page d'E/S */ u16 pd = useD ? pdrd[mode][pg] : pdr[mode][pg]; int acf = (pd >> 1) & 3, blk = (va >> 6) & 127, plf = (pd >> 8) & 127;
    u16 fault = 0;
    if (acf == 0 || acf == 2) fault = 0x8000;
    else if (wr && acf == 1) fault = 0x2000;
    if (!fault) { if (pd & 8) { if (blk < plf) fault = 0x4000; } else if (blk > plf) fault = 0x4000; }
    if (fault) {
        if (!(sr0 & 0xe000)) sr0 = (sr0 & ~0xe07e) | fault | (pg << 1) | (mode << 5);
        trap(0250, 1);
    }
    if (wr) { if (useD) pdrd[mode][pg] |= 0x40; else pdr[mode][pg] |= 0x40; }
    return (((u32)(useD ? pard[mode][pg] : par[mode][pg]) << 6) + (va & 0x1fff)) & 0x3ffff;
}
static u16 rdpa(u32 pa) { if (pa < IOBASE) return mem[pa] | (mem[pa + 1] << 8); return io_read(pa); }
static void wrpa(u32 pa, u16 v) { if (pa < IOBASE) { mem[pa] = v; mem[pa + 1] = v >> 8; } else io_write(pa, v, 0); }
u16 rdv(u16 va, int mode) { if (va == 0177776 && !ifetch && mode == 0) return psw; if (va & 1) buserr(); return rdpa(xlate(va, mode, 0)); }
void wrv(u16 va, u16 v, int mode) { if (va == 0177776 && mode == 0) { setpsw(v); return; } if (va & 1) buserr(); wrpa(xlate(va, mode, 1), v); }
u8 rdvb(u16 va, int mode) {
    u32 pa = xlate(va, mode, 0);
    if (pa < IOBASE) return mem[pa];
    u16 w = io_read(pa & ~1u); return (pa & 1) ? w >> 8 : w & 0xff;
}
void wrvb(u16 va, u8 v, int mode) {
    u32 pa = xlate(va, mode, 1);
    if (pa < IOBASE) mem[pa] = v; else io_write(pa, v, 1);
}

