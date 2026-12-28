/* processeur PDP-11/45 */
#include "pdp11.h"

/* --- processeur --- */
static u16 fetch(void) { ifetch = 1; u16 v = rdv(R[7], CM()); ifetch = 0; R[7] += 2; return v; }
static void push(u16 v) { R[6] -= 2; wrv(R[6], v, CM()); }
static u16 pop(void) { u16 v = rdv(R[6], CM()); R[6] += 2; return v; }
#define N_ 8
#define Z_ 4
#define V_ 2
#define C_ 1
static void cc(int n, int z, int v, int c) { if (pswwr) return; psw = (psw & ~15) | (n ? N_ : 0) | (z ? Z_ : 0) | (v ? V_ : 0) | (c ? C_ : 0); }
#define FN() (psw & N_)
#define FZ() (psw & Z_)
#define FV() (psw & V_)
#define FC() (psw & C_)

static int imm_addr = -1;
static int ea(int mode, int reg, int byte) {
    int inc = (byte && reg < 6) ? 1 : 2; u16 a, x;
    switch (mode) {
    case 0: return -(reg + 1);
    case 1: return R[reg];
    case 2: a = R[reg]; R[reg] += inc; if (reg == 7) imm_addr = a; return a;
    case 3: { a = R[reg]; R[reg] += 2; if (reg == 7) { ifetch = 1; u16 t = rdv(a, CM()); ifetch = 0; return t; } return rdv(a, CM()); }
    case 4: R[reg] -= inc; return R[reg];
    case 5: R[reg] -= 2; return rdv(R[reg], CM());
    case 6: x = fetch(); return (u16)(R[reg] + x);
    default: x = fetch(); a = R[reg] + x; return rdv(a, CM());
    }
}
static u16 rdo(int a, int byte) {
    if (a < 0) return byte ? (R[-a - 1] & 0xff) : R[-a - 1];
    if (a == imm_addr) { imm_addr = -1; ifetch = 1; u16 t = byte ? rdvb(a, CM()) : rdv(a, CM()); ifetch = 0; return t; }
    return byte ? rdvb(a, CM()) : rdv(a, CM());
}
static void wro(int a, int byte, u16 v) {
    if (a < 0) { int r = -a - 1; if (byte) R[r] = (R[r] & 0xff00) | (v & 0xff); else R[r] = v; return; }
    if (byte) wrvb(a, v, CM()); else wrv(a, v, CM());
}

void takevec(int vec) {
    u16 opsw = psw, opc = R[7];
    u16 npc = rdv(vec, KER), npsw = rdv(vec + 2, KER);
    setpsw((npsw & 0xcfff) | (((opsw >> 14) & 3) << 12) | 0); /* mode precedent = ancien mode courant */
    push(opsw); push(opc); R[7] = npc;
}
int pending_level(int *vec) {
    int best = -1, bv = 0;
    if (rx_pend && (rcsr & 0x40)) { best = 4; bv = 060; }
    else if (tx_pend && (xcsr & 0x40)) { best = 4; bv = 064; }
    if (rk_pend && (rk_cs & 0x40) && 5 > best) { best = 5; bv = 0220; }
    if (kw_pend && (lks & 0x40) && 6 > best) { best = 6; bv = 0100; }
    *vec = bv; return best;
}

static void single(int op, int byte, int a) {
    u32 mask = byte ? 0xff : 0xffff, sign = byte ? 0x80 : 0x8000;
    u32 d, r;
    switch (op) {
    case 050: wro(a, byte, 0); cc(0, 1, 0, 0); break;
    case 051: d = rdo(a, byte); r = ~d & mask; wro(a, byte, r); cc(r & sign, !r, 0, 1); break;
    case 052: d = rdo(a, byte); r = (d + 1) & mask; wro(a, byte, r); cc(r & sign, !r, r == sign, FC()); break;
    case 053: d = rdo(a, byte); r = (d - 1) & mask; wro(a, byte, r); cc(r & sign, !r, r == sign - 1, FC()); break;
    case 054: d = rdo(a, byte); r = (-d) & mask; wro(a, byte, r); cc(r & sign, !r, r == sign, r != 0); break;
    case 055: d = rdo(a, byte); { u32 c = FC() ? 1 : 0; r = (d + c) & mask; wro(a, byte, r); cc(r & sign, !r, (d == sign - 1) && c, (d == mask) && c); } break;
    case 056: d = rdo(a, byte); { u32 c = FC() ? 1 : 0; r = (d - c) & mask; wro(a, byte, r); cc(r & sign, !r, (d == sign) && c, (d == 0) && c); } break;
    case 057: d = rdo(a, byte); cc(d & sign, !d, 0, 0); break;
    case 060: d = rdo(a, byte); { u32 c = d & 1; r = (d >> 1) | (FC() ? sign : 0); wro(a, byte, r); int n = !!(r & sign); cc(n, !r, n ^ c, c); } break;
    case 061: d = rdo(a, byte); { u32 c = !!(d & sign); r = ((d << 1) | (FC() ? 1 : 0)) & mask; wro(a, byte, r); int n = !!(r & sign); cc(n, !r, n ^ c, c); } break;
    case 062: d = rdo(a, byte); { u32 c = d & 1; r = (d >> 1) | (d & sign); wro(a, byte, r); int n = !!(r & sign); cc(n, !r, n ^ c, c); } break;
    case 063: d = rdo(a, byte); { u32 c = !!(d & sign); r = (d << 1) & mask; wro(a, byte, r); int n = !!(r & sign); cc(n, !r, n ^ c, c); } break;
    case 067: r = FN() ? 0xffff : 0; wro(a, 0, r); cc(FN(), !FN(), 0, FC()); break;
    }
}

int run_one(void) {
    pswwr = 0;
    u16 ir = fetch();
    int cm = CM();
    switch (ir >> 12) {
    case 0: {
        int hi = ir >> 8;
        if (hi == 0) {
            if (ir < 7) {
                switch (ir) {
                case 0: if (cm != KER) trap(04, 0); halted = 1; return 0;
                case 1: waiting = 1; return 0;
                case 2: case 6: { u16 pc = pop(), nw = pop();
                    if (cm != KER) nw = (nw & 0x1f) | (psw & 0xe0) | ((nw | psw) & 0xf000); else nw &= 0xf0ff;
                    R[7] = pc; setpsw(nw); } return 0;
                case 3: trap(014, 0);
                case 4: trap(020, 0);
                case 5: rx_pend = tx_pend = rk_pend = kw_pend = 0; return 0;
                }
            }
            if ((ir >> 3) == 020) { int r = ir & 7; R[7] = R[r]; R[r] = pop(); return 0; }
            if ((ir >> 3) == 023) { if (cm == KER) psw = (psw & ~0xe0) | ((ir & 7) << 5); return 0; }
            if ((ir & 0xffe0) == 0240) { int s = ir & 020; int m = ir & 15; if (s) psw |= m; else psw &= ~m; return 0; }
            if ((ir >> 6) == 1) { int a = ea((ir >> 3) & 7, ir & 7, 0); if (a < 0) trap(010, 0); R[7] = a; return 0; }
            if ((ir >> 6) == 3) { int a = ea((ir >> 3) & 7, ir & 7, 0); u16 d = rdo(a, 0); u16 r = (d << 8) | (d >> 8); wro(a, 0, r); cc(r & 0x80, !(r & 0xff), 0, 0); return 0; }
            trap(010, 0);
        }
        if (hi >= 1 && hi <= 7) {
            int off = (s32)(int8_t)(ir & 0xff) * 2, tk = 0;
            switch (hi) { case 1: tk = 1; break; case 2: tk = !FZ(); break; case 3: tk = !!FZ(); break;
                case 4: tk = !(!FN() == !FV()) ? 0 : 1; break;
                case 5: tk = (!FN() != !FV()); break;
                case 6: tk = !(FZ() || (!FN() != !FV())); break;
                case 7: tk = (FZ() || (!FN() != !FV())); break; }
            if (tk) R[7] += off; return 0;
        }
        if ((ir >> 9) == 4) {                       /* JSR */
            int r = (ir >> 6) & 7; int a = ea((ir >> 3) & 7, ir & 7, 0); if (a < 0) trap(010, 0);
            u16 old = R[r]; push(old); R[r] = R[7]; R[7] = a; return 0;
        }
        { int op = (ir >> 6) & 077;
          if (op == 064) { /* MARK */ R[6] = R[7] + 2 * (ir & 077); R[7] = R[5]; R[5] = pop(); return 0; }
          if (op == 065) { /* MFPI */
              int m = (ir >> 3) & 7, r = ir & 7; u16 v;
              if (m == 0) { if (r == 6) v = (PM() == CM()) ? R[6] : stk[PM()]; else v = R[r]; }
              else { int a = ea(m, r, 0); ifetch = 1; v = rdv(a, PM()); ifetch = 0; }
              push(v); cc(v & 0x8000, !v, 0, FC()); return 0; }
          if (op == 066) { /* MTPI */
              int m = (ir >> 3) & 7, r = ir & 7; u16 v = pop();
              if (m == 0) { if (r == 6) { if (PM() == CM()) R[6] = v; else stk[PM()] = v; } else R[r] = v; }
              else { int a = ea(m, r, 0); ifetch = 1; wrv(a, v, PM()); ifetch = 0; }
              cc(v & 0x8000, !v, 0, FC()); return 0; }
          if (op >= 050 && op <= 067) { int a = ea((ir >> 3) & 7, ir & 7, 0); single(op, 0, a); return 0; }
        }
        trap(010, 0);
    }
    case 7: {
        int r = (ir >> 6) & 7, op = (ir >> 9) & 7;
        if (op == 7) { if (--R[r]) R[7] -= 2 * (ir & 077); return 0; }          /* SOB */
        if (op > 4) trap(010, 0);
        int a = ea((ir >> 3) & 7, ir & 7, 0);
        u16 s;
        switch (op) {
        case 0: { s = rdo(a, 0); s32 p = (s32)(s16)R[r] * (s32)(s16)s; if (r & 1) R[r] = p; else { R[r] = p >> 16; R[r + 1] = p; }
                  cc(p < 0, !p, 0, p < -32768 || p > 32767); } break;
        case 1: { s = rdo(a, 0); if (s == 0) { cc(0, 0, 1, 1); break; }
                  s32 dv = (s32)(((u32)R[r] << 16) | R[r | 1]); s32 q = dv / (s32)(s16)s, rem = dv % (s32)(s16)s;
                  if (q > 32767 || q < -32768) { cc(0, 0, 1, 0); break; }
                  R[r] = q; R[r | 1] = rem; cc(q < 0, !q, 0, 0); } break;
        case 2: { int cnt = rdo(a, 0) & 077; if (cnt & 040) cnt -= 64; s32 v = (s16)R[r]; int c = 0, vv = 0;
                  if (cnt > 0) { for (int i = 0; i < cnt; i++) { c = !!(v & 0x8000 ? 1 : (v & 0x8000)); u16 o = v; c = o >> 15; v = (u16)(v << 1); if (((u16)v ^ o) & 0x8000) vv = 1; } }
                  else if (cnt < 0) { for (int i = 0; i < -cnt; i++) { c = v & 1; v >>= 1; } }
                  R[r] = v; cc(v & 0x8000, !(u16)v, vv, c); } break;
        case 3: { int cnt = rdo(a, 0) & 077; if (cnt & 040) cnt -= 64; u32 uv = ((u32)R[r] << 16) | R[r | 1]; s32 v = (s32)uv; int c = 0, vv = 0;
                  if (cnt > 0) { for (int i = 0; i < cnt; i++) { u32 o = v; c = o >> 31; v = (s32)(o << 1); if (((u32)v ^ o) & 0x80000000u) vv = 1; } }
                  else if (cnt < 0) { for (int i = 0; i < -cnt; i++) { c = v & 1; v >>= 1; } }
                  R[r] = (u32)v >> 16; R[r | 1] = v; cc(v < 0, !v, vv, c); } break;
        case 4: { u16 d = rdo(a, 0) ^ R[r]; wro(a, 0, d); cc(d & 0x8000, !d, 0, FC()); } break;
        }
        return 0;
    }
    case 010: {
        int hi = (ir >> 8) & 0xf;           /* ir>>8 vaut 0x80..0x8f */
        if (hi <= 7) {
            int off = (s32)(int8_t)(ir & 0xff) * 2, tk = 0;
            switch (hi) { case 0: tk = !FN(); break; case 1: tk = !!FN(); break;
                case 2: tk = !(FC() || FZ()); break; case 3: tk = (FC() || FZ()); break;
                case 4: tk = !FV(); break; case 5: tk = !!FV(); break; case 6: tk = !FC(); break; case 7: tk = !!FC(); break; }
            if (tk) R[7] += off; return 0;
        }
        if (hi == 8) trap(030, 0);
        if (hi == 9) trap(034, 0);
        { int op = (ir >> 6) & 077;
          if (op == 064) { int a = ea((ir >> 3) & 7, ir & 7, 1); u16 v = rdo(a, 1); if (cm == KER) psw = (psw & 0xff00) | (v & 0xef); else psw = (psw & 0xfff0) | (v & 15); return 0; } /* MTPS */
          if (op == 067) { int a = ea((ir >> 3) & 7, ir & 7, 1); u16 v = psw & 0xff; if (a < 0) { R[-a - 1] = (s16)(int8_t)v; } else wro(a, 1, v); cc(v & 0x80, !v, 0, FC()); return 0; } /* MFPS */
          if (op == 065) { int m = (ir >> 3) & 7, r = ir & 7; u16 v; if (m == 0) { if (r == 6) v = (PM() == CM()) ? R[6] : stk[PM()]; else v = R[r]; } else { int a = ea(m, r, 0); v = rdv(a, PM()); } push(v); cc(v & 0x8000, !v, 0, FC()); return 0; } /* MFPD */
          if (op == 066) { int m = (ir >> 3) & 7, r = ir & 7; u16 v = pop(); if (m == 0) { if (r == 6) { if (PM() == CM()) R[6] = v; else stk[PM()] = v; } else R[r] = v; } else { int a = ea(m, r, 0); wrv(a, v, PM()); } cc(v & 0x8000, !v, 0, FC()); return 0; } /* MTPD */
          if (op >= 050 && op <= 063 || op == 067) { int a = ea((ir >> 3) & 7, ir & 7, 1); single(op, 1, a); return 0; }
        }
        trap(010, 0);
    }
    case 017: {                                         /* FP11 : seulement le registre d'etat */
        static u16 fps; static u16 acc[6][4];
        if ((ir & 0177400) == 0172400 || (ir & 0177400) == 0174000) {                         /* LDF / STF */
            int n = (fps & 0200) ? 4 : 2, m = (ir >> 3) & 7, r = ir & 7, ac = (ir >> 6) & 3; int a;
            if (m == 0) { if (r > 5) trap(010, 0); if ((ir & 0177400) == 0172400) memcpy(acc[ac], acc[r], 8); else memcpy(acc[r], acc[ac], 8); return 0; }
            if (m == 2 && r != 7) { a = R[r]; R[r] += n * 2; }
            else if (m == 4) { R[r] -= n * 2; a = R[r]; }
            else a = ea(m, r, 0);
            if ((ir & 0177400) == 0172400) { for (int i = 0; i < 4; i++) acc[ac][i] = (i < n) ? rdv(a + i * 2, CM()) : 0; }
            else { for (int i = 0; i < n; i++) wrv(a + i * 2, acc[ac][i], CM()); }
            return 0;
        }
        if (ir == 0170000) { psw = (psw & ~15) | ((fps >> 0) & 15); return 0; }               /* CFCC */
        if (ir == 0170001) { fps &= ~0200; return 0; }                                        /* SETF */
        if (ir == 0170002) { fps &= ~0100; return 0; }                                        /* SETI */
        if (ir == 0170011) { fps |= 0200; return 0; }                                         /* SETD */
        if (ir == 0170012) { fps |= 0100; return 0; }                                         /* SETL */
        int op = (ir >> 6) & 077;
        if (op == 1) { int a = ea((ir >> 3) & 7, ir & 7, 0); fps = rdo(a, 0); return 0; }     /* LDFPS */
        if (op == 2) { int a = ea((ir >> 3) & 7, ir & 7, 0); wro(a, 0, fps); return 0; }      /* STFPS */
        if (op == 3) { int a = ea((ir >> 3) & 7, ir & 7, 0); wro(a, 0, 0); return 0; }       /* STST (approx.) */
        trap(010, 0);
    }
    default: {
        int op = ir >> 12; int byte = op >> 3; int issub = (op == 016); op &= 7; if (issub) byte = 0;
        int sm = (ir >> 9) & 7, sr = (ir >> 6) & 7, dm = (ir >> 3) & 7, dr = ir & 7;
        u32 mask = byte ? 0xff : 0xffff, sign = byte ? 0x80 : 0x8000;
        int sa = ea(sm, sr, byte); u32 s = rdo(sa, byte);
        if (op == 6) {                                  /* ADD (word) ou SUB (word, bit15) */
            int da = ea(dm, dr, 0); u32 d = rdo(da, 0), r;
            if (!issub) { r = d + s; wro(da, 0, r); cc(r & 0x8000, !(r & 0xffff), ((s ^ r) & (d ^ r)) & 0x8000, r > 0xffff); }
            else { r = d - s; wro(da, 0, r); cc(r & 0x8000, !(r & 0xffff), ((s ^ d) & (r ^ d)) & 0x8000, s > d); }
            return 0;
        }
        if (op == 1) {                                  /* MOV */
            int da = ea(dm, dr, byte);
            if (byte && da < 0) { R[-da - 1] = (s16)(int8_t)s; } else wro(da, byte, s);
            cc(s & sign, !(s & mask), 0, FC()); return 0;
        }
        int da = ea(dm, dr, byte); u32 d = rdo(da, byte), r;
        switch (op) {
        case 2: r = s - d; cc(r & sign, !(r & mask), ((s ^ d) & (s ^ r)) & sign, (s & mask) < (d & mask)); break;
        case 3: r = s & d; cc(r & sign, !(r & mask), 0, FC()); break;
        case 4: r = d & ~s; wro(da, byte, r); cc(r & sign, !(r & mask), 0, FC()); break;
        case 5: r = d | s; wro(da, byte, r); cc(r & sign, !(r & mask), 0, FC()); break;
        }
        return 0;
    }
    }
    return 0;
}

