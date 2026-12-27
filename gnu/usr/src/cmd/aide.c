#include "libc.h"
int main(void)
{
    puts_("Cote GNU-hybride : numeros d'appels de Linux, options longues (--help, --version).");
    puts_("Commandes : ls cat echo head wc grep cp mv rm mkdir rmdir ln touch chmod");
    puts_("            pwd env id ps kill sleep uname clear essai arret");
    puts_("Shell     : | < > >> 2> ; && || & $VAR $? * ? cd export unset exit");
    puts_("Essayez   : essai ; uname -a ; ls --all -l /etc");
    return 0;
}
