/* retour d'un gestionnaire de signal : sigreturn, appel BSD 184 */
.section .text
.global __retour_signal
__retour_signal:
    mov $0x20000b8, %rax
    syscall
