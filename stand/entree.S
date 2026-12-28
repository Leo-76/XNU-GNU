/* entete Multiboot 1 et passage en C (32 bits) */
.section .multiboot, "a"
.align 4
.long 0x1BADB002, 3, -(0x1BADB002 + 3)
.section .bss
.align 16
.skip 16384
pile:
.section .text
.global _start
_start:
    cli
    mov $pile, %esp
    push %ebx
    push %eax
    call principal
1:  hlt
    jmp 1b
/* sauter(entree, informations) : meme etat qu'un chargeur Multiboot */
.global sauter
sauter:
    mov 4(%esp), %ecx
    mov 8(%esp), %ebx
    mov $0x2BADB002, %eax
    jmp *%ecx
