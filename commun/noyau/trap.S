/* Entrees d'interruption, retour au mode utilisateur, changement de contexte */
.section .text
.macro VEC n
vec\n:
  .if (\n != 8) && (\n < 10 || \n > 14) && (\n != 17)
    pushq $0
  .endif
    pushq $\n
    jmp commun
.endm
.altmacro
.set i, 0
.rept 48
    VEC %i
    .set i, i+1
.endr
.noaltmacro
.global commun
commun:
    push %rax
    push %rbx
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %rbp
    push %r8
    push %r9
    push %r10
    push %r11
    push %r12
    push %r13
    push %r14
    push %r15
    cld
    mov %rsp, %rdi
    mov %rsp, %rbx
    and $-16, %rsp
    call trap
    mov %rbx, %rsp
.global retour_trap
retour_trap:
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rbp
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rbx
    pop %rax
    add $16, %rsp
    iretq

/* swtch(&ancien_sp, nouveau_sp) */
.global swtch
swtch:
    push %rbp
    push %rbx
    push %r12
    push %r13
    push %r14
    push %r15
    mov %rsp, (%rdi)
    mov %rsi, %rsp
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %rbx
    pop %rbp
    ret

.section .rodata
.align 8
.macro ADR n
    .quad vec\n
.endm
.global vecteurs
vecteurs:
.altmacro
.set i, 0
.rept 48
    ADR %i
    .set i, i+1
.endr
.noaltmacro
