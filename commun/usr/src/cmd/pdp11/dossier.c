#include "hote.h"
#include "pdp11.h"

/* V6 et V7 lisent un dossier comme un fichier d'entrees de 16 octets (inode, nom de 14) */
static int sortie, a_la_racine;
static unsigned long point;
static void entree(unsigned long ino_long, const char *nom)
{
    u8 ent[16];
    /* a la racine du programme, « .. » doit etre « . » (pwd de V6 et V7 s'y arrete) */
    if (a_la_racine && !strcmp(nom, "..")) ino_long = point;
    u16 ino = numero_inode(ino_long);
    memset(ent, 0, sizeof ent);
    ent[0] = ino & 0xFF; ent[1] = ino >> 8;
    for (int i = 0; i < 14 && nom[i]; i++) ent[2 + i] = nom[i];
    write(sortie, ent, 16);
}
int ouvre_dossier(const char *p)
{
    struct stat s;
    a_la_racine = est_racine(p);
    point = stat(p, &s) ? 0 : (unsigned long)s.st_ino;
    sortie = fichier_temporaire();
    if (sortie < 0) return -1;
    if (parcourt_dossier(p, entree)) { close(sortie); return -1; }
    lseek(sortie, 0, SEEK_SET);
    return sortie;
}
