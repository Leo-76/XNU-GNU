/* eteint la machine (QEMU) ; ailleurs le noyau s'arrete et on coupe le courant */
#include "libc.h"
int main(void) { arret(); erreur("arret", "refus"); return 1; }
