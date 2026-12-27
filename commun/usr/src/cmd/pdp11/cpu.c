/* Processeur PDP-11/45 en mode utilisateur, écrit de zéro.
   Un PDP-11 a huit registres de 16 bits (R6 = pile, R7 = compteur de programme),
   quatre drapeaux (N Z V C) et une mémoire de 64 Ko adressée à l'octet, petit-boutiste.
   Presque toute instruction désigne ses opérandes par un champ de 6 bits :
   3 bits de mode d'adressage + 3 bits de registre. */
#include "pdp11.h"

u16 r[8];
int N, Z, V, C;
u8 mem_i[65536], mem_d[65536];      /* instructions et données */
int separes;                        /* 1 : deux espaces distincts (magic 0411) */
u32 brk_haut, pile_bas;             /* zones de données valides */
jmp_buf faute;
u16 pc_instruction;

/* ---------- mémoire ---------- */
static void verifie(u16 a)
{
    if (a < brk_haut || a >= pile_bas) return;
    if (a >= (u16)(r[6] - 64)) { pile_bas = a & ~63u; return; }   /* la pile grandit */
    longjmp(faute, V7_SIGSEGV);
}
/* un « lieu » : un registre (REG), une adresse de l'espace I (ESP_I) ou de données */
#define REG   0x20000u
#define ESP_I 0x10000u
static u8 *octet_de(u32 l)
{
    if ((l & ESP_I) && separes) return &mem_i[l & 0xFFFF];
    verifie((u16)l);
    return &mem_d[l & 0xFFFF];
}
static u16 lit(u32 l, int oct)
{
    if (l & REG) return oct ? r[l & 7] & 0xFF : r[l & 7];
    if (oct) return *octet_de(l);
    if (l & 1) longjmp(faute, V7_SIGBUS);          /* mot à adresse impaire */
    u8 *p = octet_de(l);
    return p[0] | p[1] << 8;
}
static void ecrit(u32 l, int oct, u16 v)
{
    if (l & REG) { r[l & 7] = oct ? (r[l & 7] & 0xFF00) | (v & 0xFF) : v; return; }
    if (!oct && (l & 1)) longjmp(faute, V7_SIGBUS);
    u8 *p = octet_de(l);
    p[0] = (u8)v;
    if (!oct) p[1] = v >> 8;
}
u16 lit_d(u16 a) { return lit(a, 0); }
void ecrit_d(u16 a, u16 v) { ecrit(a, 0, v); }
static u16 suivant(void) { u16 v = lit(r[7] | ESP_I, 0); r[7] += 2; return v; }

/* ---------- modes d'adressage ---------- */
static u32 lieu(int champ, int oct)
{
    int mode = champ >> 3, n = champ & 7;
    int pas = (oct && n < 6) ? 1 : 2;
    u32 esp = n == 7 ? ESP_I : 0;          /* via R7 : on lit dans les instructions */
    u16 a;
    switch (mode) {
    case 0: return REG | n;                                          /* Rn      */
    case 1: return r[n] | esp;                                       /* (Rn)    */
    case 2: a = r[n]; r[n] += pas; return a | esp;                   /* (Rn)+   */
    case 3: a = r[n]; r[n] += 2; return lit(a | esp, 0);             /* @(Rn)+  */
    case 4: r[n] -= pas; return r[n] | esp;                          /* -(Rn)   */
    case 5: r[n] -= 2; return lit(r[n] | esp, 0);                    /* @-(Rn)  */
    case 6: a = suivant(); return (u16)(a + r[n]);                   /* X(Rn)   */
    default: a = suivant(); return lit((u16)(a + r[n]), 0);          /* @X(Rn)  */
    }
}

static void nz(u16 v, int oct) { N = !!(v & (oct ? 0x80 : 0x8000)); Z = !(v & (oct ? 0xFF : 0xFFFF)); }

/* décalage arithmétique de « bits » bits, de n positions (n < 0 : vers la droite) */
static u32 decale(u32 v, int n, int bits)
{
    u32 masque = bits == 32 ? 0xFFFFFFFFu : 0xFFFFu, signe = 1u << (bits - 1);
    V = 0; C = 0;
    for (; n > 0; n--) { C = !!(v & signe); u32 w = (v << 1) & masque; if ((w ^ v) & signe) V = 1; v = w; }
    for (; n < 0; n++) { C = v & 1; v = (v >> 1) | (v & signe); }
    N = !!(v & signe); Z = !v;
    return v;
}

static void operation_double(u16 ins)
{
    int op = (ins >> 12) & 7, oct = (ins >> 15) && op != 6;
    u16 m = oct ? 0xFF : 0xFFFF, s = oct ? 0x80 : 0x8000;
    u16 a = lit(lieu((ins >> 6) & 077, oct), oct);
    u32 ld = lieu(ins & 077, oct);
    u16 b, v;
    switch (op) {
    case 1:                                                     /* MOV */
        nz(a, oct); V = 0;
        if (oct && (ld & REG)) r[ld & 7] = (u16)(int8_t)a; else ecrit(ld, oct, a);
        return;
    case 2:                                                     /* CMP : a - b */
        b = lit(ld, oct); v = (a - b) & m;
        nz(v, oct); C = a < b; V = ((a ^ b) & s) && !((b ^ v) & s); return;
    case 3: v = a & lit(ld, oct); nz(v, oct); V = 0; return;    /* BIT */
    case 4: v = lit(ld, oct) & ~a & m; break;                   /* BIC */
    case 5: v = lit(ld, oct) | a; break;                        /* BIS */
    default:
        b = lit(ld, 0);
        if (ins >> 15) { v = b - a; C = b < a; V = ((a ^ b) & s) && !((a ^ v) & s); }   /* SUB */
        else           { v = a + b; C = (u32)a + b > 0xFFFF; V = !((a ^ b) & s) && ((a ^ v) & s); }  /* ADD */
        nz(v, 0); ecrit(ld, 0, v); return;
    }
    nz(v, oct); V = 0; ecrit(ld, oct, v);
}

static void operation_simple(u16 ins)
{
    int op = (ins >> 6) & 077, oct = ins >> 15;
    u16 m = oct ? 0xFF : 0xFFFF, s = oct ? 0x80 : 0x8000;
    u32 l = lieu(ins & 077, oct);
    u16 d = op == 050 ? 0 : lit(l, oct), v = d;
    int c;
    switch (op) {
    case 050: v = 0; C = V = 0; break;                                  /* CLR */
    case 051: v = ~d & m; C = 1; V = 0; break;                          /* COM */
    case 052: v = (d + 1) & m; V = v == s; break;                       /* INC */
    case 053: v = (d - 1) & m; V = d == s; break;                       /* DEC */
    case 054: v = -d & m; C = v != 0; V = v == s; break;                /* NEG */
    case 055: v = (d + C) & m; V = C && d == s - 1; C = C && d == m; break;   /* ADC */
    case 056: v = (d - C) & m; V = d == s; C = C && d == 0; break;      /* SBC */
    case 057: nz(d, oct); C = V = 0; return;                            /* TST */
    case 060: c = d & 1; v = (d >> 1) | (C ? s : 0); C = c; V = !!(v & s) ^ C; break;   /* ROR */
    case 061: c = !!(d & s); v = ((d << 1) | C) & m; C = c; V = !!(v & s) ^ C; break;   /* ROL */
    case 062: C = d & 1; v = (d >> 1) | (d & s); V = !!(v & s) ^ C; break;              /* ASR */
    case 063: C = !!(d & s); v = (d << 1) & m; V = !!(v & s) ^ C; break;                /* ASL */
    default: longjmp(faute, V7_SIGILL);
    }
    nz(v, oct);
    ecrit(l, oct, v);
}

/* Extension arithmétique : MUL DIV ASH ASHC XOR SOB (opcodes 07xxxx) */
static void operation_etendue(u16 ins)
{
    int op = (ins >> 9) & 7, n = (ins >> 6) & 7;
    if (op == 7) {                                                      /* SOB */
        if (--r[n]) r[7] -= 2 * (ins & 077);
        return;
    }
    u32 l = lieu(ins & 077, 0);
    if (op == 4) { u16 v = lit(l, 0) ^ r[n]; nz(v, 0); V = 0; ecrit(l, 0, v); return; }
    int16_t src = (int16_t)lit(l, 0);
    int nb = src & 077; if (nb & 040) nb -= 64;
    u32 paire = (u32)r[n] << 16 | r[n | 1];
    if (op == 0) {                                                      /* MUL */
        int32_t p = (int32_t)(int16_t)r[n] * src;
        r[n] = p >> 16; r[n | 1] = (u16)p;
        N = p < 0; Z = !p; V = 0; C = p < -32768 || p > 32767;
    } else if (op == 1) {                                               /* DIV */
        int32_t a = (int32_t)paire;
        if (!src) { V = C = 1; return; }
        if (a == INT32_MIN && src == -1) { V = 1; C = 0; return; }
        int32_t q = a / src;
        if (q > 32767 || q < -32768) { V = 1; C = 0; return; }
        r[n] = (u16)q; r[n | 1] = (u16)(a % src);
        N = q < 0; Z = !q; V = C = 0;
    } else if (op == 2) {                                               /* ASH */
        r[n] = (u16)decale(r[n], nb, 16);
    } else if (op == 3) {                                               /* ASHC */
        u32 v = decale(paire, nb, 32);
        r[n] = v >> 16; r[n | 1] = (u16)v;
    } else
        longjmp(faute, V7_SIGILL);
}

static int condition(u16 ins)
{
    switch (ins & 0xFF00) {
    case 0000400: return 1;              case 0001000: return !Z;
    case 0001400: return Z;              case 0002000: return N == V;
    case 0002400: return N != V;         case 0003000: return !Z && N == V;
    case 0003400: return Z || N != V;    case 0100000: return !N;
    case 0100400: return N;              case 0101000: return !C && !Z;
    case 0101400: return C || Z;         case 0102000: return !V;
    case 0102400: return V;              case 0103000: return !C;
    case 0103400: return C;
    default: return -1;                  /* pas un branchement */
    }
}

/* Exécute une instruction */
void cpu_pas(void)
{
    pc_instruction = r[7];
    u16 ins = suivant();
    int haut = (ins >> 12) & 7;

    if (haut >= 1 && haut <= 6) { operation_double(ins); return; }
    if ((ins & 0170000) == 0070000) { operation_etendue(ins); return; }
    if ((ins & 0170000) == 0170000) {       /* virgule flottante : seuls SETF/SETI/SETD/SETL */
        if (ins == 0170001 || ins == 0170002 || ins == 0170011 || ins == 0170012) return;
        longjmp(faute, V7_SIGILL);
    }
    int b = condition(ins);
    if (b >= 0) { if (b) r[7] += 2 * (int8_t)(ins & 0xFF); return; }
    if ((ins & 0177400) == 0104400) { appel_systeme(ins & 077); return; }   /* TRAP */
    if ((ins & 0177400) == 0104000) longjmp(faute, V7_SIGEMT);
    if ((ins & 0177000) == 0004000) {                                   /* JSR */
        u32 l = lieu(ins & 077, 0); int n = (ins >> 6) & 7;
        if (l & REG) longjmp(faute, V7_SIGILL);
        r[6] -= 2; ecrit(r[6], 0, r[n]); r[n] = r[7]; r[7] = (u16)l; return;
    }
    if ((ins & 0177700) == 0000100) {                                   /* JMP */
        u32 l = lieu(ins & 077, 0);
        if (l & REG) longjmp(faute, V7_SIGILL);
        r[7] = (u16)l; return;
    }
    if ((ins & 0177770) == 0000200) {                                   /* RTS */
        int n = ins & 7;
        r[7] = r[n]; r[n] = lit(r[6], 0); r[6] += 2; return;
    }
    if (ins >= 0000240 && ins <= 0000277) {                /* CLC, SEZ... */
        int v = !!(ins & 020);
        if (ins & 010) N = v;
        if (ins & 004) Z = v;
        if (ins & 002) V = v;
        if (ins & 001) C = v;
        return;
    }
    if (ins == 2 || ins == 6) {                                         /* RTI, RTT */
        r[7] = lit(r[6], 0); r[6] += 2;
        u16 p = lit(r[6], 0); r[6] += 2;
        N = !!(p & 8); Z = !!(p & 4); V = !!(p & 2); C = p & 1; return;
    }
    if ((ins & 0177700) == 0000300) {                                   /* SWAB */
        u32 l = lieu(ins & 077, 0); u16 v = lit(l, 0);
        v = v << 8 | v >> 8; nz(v & 0xFF, 1); V = C = 0; ecrit(l, 0, v); return;
    }
    if ((ins & 0177700) == 0006700) {                                   /* SXT */
        u32 l = lieu(ins & 077, 0); Z = !N; V = 0; ecrit(l, 0, N ? 0xFFFF : 0); return;
    }
    int op = (ins >> 6) & 0777;
    if (op >= 050 && op <= 063) { operation_simple(ins); return; }
    if (op >= 01050 && op <= 01063) { operation_simple(ins); return; }
    longjmp(faute, ins == 3 ? V7_SIGTRAP : ins == 4 ? V7_SIGIOT : V7_SIGILL);
}
