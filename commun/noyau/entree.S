/* « syscall » : on construit le meme cadre que pour une interruption, et le
   retour se fait par iretq (voir trap.S). Un seul processeur, IF coupe. */
.section .text
.global entree_syscall
entree_syscall:
    mov %rsp, pile_programme(%rip)
    mov pile_noyau(%rip), %rsp
    pushq $0x23                     /* ss */
    pushq pile_programme(%rip)      /* rsp */
    pushq %r11                      /* rflags */
    pushq $0x1B                     /* cs */
    pushq %rcx                      /* rip */
    pushq $0                        /* err */
    pushq $128                      /* vec : appel systeme */
    jmp commun
.section .bss
.align 8
pile_programme: .quad 0
