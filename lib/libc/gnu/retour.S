/* retour d'un gestionnaire de signal : sigreturn, 15 */
.section .text
.global __retour_signal
__retour_signal:
    mov $15, %rax
    syscall
