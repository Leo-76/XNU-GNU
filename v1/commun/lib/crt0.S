/* entree d'un programme : argc, argv, envp sont sur la pile */
.section .text.start,"ax"
.global _start
_start:
    mov (%rsp), %rdi
    lea 8(%rsp), %rsi
    mov %rdi, %rax
    lea 16(%rsp,%rax,8), %rdx
    mov %rdx, environ(%rip)
    and $-16, %rsp
    call main
    mov %eax, %edi
    call exit
