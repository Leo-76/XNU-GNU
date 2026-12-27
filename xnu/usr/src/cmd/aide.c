#include "libc.h"
int main(void)
{
    puts_("Cote XNU-hybride : appels BSD (retenue + errno BSD), traps Mach, options courtes a la BSD.");
    puts_("Commandes : ls cat echo head wc grep cp mv rm mkdir rmdir ln touch chmod");
    puts_("            pwd env id ps kill sleep uname clear essai mach arret");
    puts_("Shell     : | < > >> 2> ; && || & $VAR $? * ? cd export unset exit");
    puts_("Essayez   : essai ; mach ; uname -a ; ls -lF /etc");
    return 0;
}
