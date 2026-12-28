/* Demarrage Multiboot 1 (QEMU -kernel ou GRUB) : mode protege 32 bits -> mode long.
   Le premier Go physique est projete a l'identique, en supervision seule. */
.set FLAGS, 3
.section .multiboot
.align 4
.long 0x1BADB002, FLAGS, -(0x1BADB002 + FLAGS)

.section .bss
.align 4096
.global pml4_noyau, pdpt_noyau, pd_noyau
pml4_noyau: .skip 4096
pdpt_noyau: .skip 4096
pd_noyau:   .skip 4096
.align 16
.skip 16384
pile_boot:

.section .rodata
.align 16
gdt32:
    .quad 0, 0x00AF9A000000FFFF, 0x00CF92000000FFFF
gdt32_ptr:
    .word 23
    .long gdt32

.section .text
.code32
.global _start
_start:
    cli
    mov %eax, %esi                /* magie */
    mov %ebx, %edi                /* informations Multiboot */
    mov $pile_boot, %esp
    xor %ecx, %ecx
1:  mov %ecx, %eax
    shl $21, %eax
    or $0x83, %eax                /* 2 Mo, present, ecriture */
    mov %eax, pd_noyau(,%ecx,8)
    inc %ecx
    cmp $512, %ecx
    jne 1b
    mov $pd_noyau, %eax
    or $3, %eax
    mov %eax, pdpt_noyau
    mov $pdpt_noyau, %eax
    or $7, %eax
    mov %eax, pml4_noyau
    mov %cr4, %eax
    or $0x20, %eax
    mov %eax, %cr4
    mov $pml4_noyau, %eax
    mov %eax, %cr3
    mov $0xC0000080, %ecx
    rdmsr
    or $0x100, %eax
    wrmsr
    mov %cr0, %eax
    or $0x80010000, %eax          /* PG + WP */
    mov %eax, %cr0
    lgdt gdt32_ptr
    ljmp $0x08, $long64
.code64
long64:
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %ss
    mov %ax, %fs
    mov %ax, %gs
    mov $pile_boot, %rsp
    mov %esi, %esi
    mov %edi, %edi
    xchg %rdi, %rsi               /* kmain(magie, info) */
    call kmain
2:  hlt
    jmp 2b
