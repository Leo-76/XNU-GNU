#include "chargeur.h"
void principal(u32 magie, const u32 *mbi)
{
    struct choix c = { NOYAU_XNU, 0, 0, 0, 0, 0 };
    ecran_init();
    if (magie != 0x2BADB002 || !(mbi[0] & 8) || mbi[5] < 2) {
        efface(); texte(2, 2, "Il faut les deux noyaux en modules Multiboot.", 7); affiche();
        for (;;) __asm__ volatile("hlt");
    }
    menu(&c);
    lancer(&c, mbi);
}
