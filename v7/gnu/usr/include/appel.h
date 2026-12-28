/* Appel systeme « facon GNU/Linux » : numero Linux dans rax, arguments rdi rsi rdx r10 r8,
   erreur rendue negative dans rax. « syscall » detruit rcx et r11. */
#ifndef APPEL_H
#define APPEL_H
static inline long __appel(long n, long a, long b, long c, long d, long e)
{
    register long r10 __asm__("r10") = d;
    register long r8 __asm__("r8") = e;
    long r;
    __asm__ volatile("syscall" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c), "r"(r10), "r"(r8) : "rcx", "r11", "memory");
    return r;
}
#endif
