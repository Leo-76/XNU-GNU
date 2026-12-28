/* disque RK05 : son image est en memoire, les ecritures ne survivent pas a l'emulateur */
#include "pdp11.h"

u8 rk05[RK_MAX];

void disk_go(void) {
    int cmd = (rk_cs >> 1) & 7;
    rk_cs &= ~1; rk_er = 0;
    if (rk_da >> 13) {                      /* un seul lecteur : les autres n'existent pas */
        rk_er = 0x80; rk_cs = (rk_cs | 0xC000) & ~0x80; rk_wait = 410; return;
    }
    rk_cs &= ~0xC000;
    if (cmd == 0) { rk_cs |= 0x80; rk_pend = !!(rk_cs & 0x40); return; }        /* reset */
    if (cmd == 1 || cmd == 2) {
        int cyl = (rk_da >> 5) & 0xff, surf = (rk_da >> 4) & 1, sec = rk_da & 15;
        long blk = ((long)cyl * 2 + surf) * 12 + sec;
        u32 words = (u32)(-(s16)rk_wc) & 0xffff; if (rk_wc == 0) words = 0;
        u32 addr = rk_ba | (((rk_cs >> 4) & 3) << 16);
        long pos = blk * 512;
        static u8 buf[512];
        u32 done = 0;
        while (done < words) {
            int n = (words - done > 256) ? 256 : (int)(words - done);
            if (cmd == 2) {
                memset(buf, 0, 512);
                if (pos + 512 <= RK_MAX) memcpy(buf, rk05 + pos, 512);
                for (int i = 0; i < n * 2; i++) { u32 a = addr + i; if (a < IOBASE) mem[a] = buf[i]; }
            } else {
                for (int i = 0; i < 512; i++) { u32 a = addr + i; buf[i] = (i < n * 2 && a < IOBASE) ? mem[a] : 0; }
                if (pos + 512 <= RK_MAX) memcpy(rk05 + pos, buf, 512);
            }
            addr += n * 2; pos += 512; done += n;
        }
        rk_wc = 0; rk_ba = addr & 0xffff; rk_cs = (rk_cs & ~0x30) | (((addr >> 16) & 3) << 4);
        long nb = blk + (done + 255) / 256; /* adresse disque apres transfert */
        long s2 = nb % 12, t = nb / 12; rk_da = (u16)(((t >> 1) << 5) | ((t & 1) << 4) | s2);
    }
    rk_cs &= ~0x80; rk_wait = 410;
}

