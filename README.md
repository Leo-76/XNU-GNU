# XNU-GNU

Deux noyaux d'apprentissage, XNU et GNU imités, sur un même CD avec un menu de démarrage.
L'entrée 4 lance UNIX V6 sur un PDP-11 émulé. Essayé sous QEMU seulement.

    ./release/construire.sh    # build/xnu-gnu.iso (x86_64-elf-gcc + Docker)
    python3 tests/essais.py    # essais

## Arborescence

    stand/            chargeur à menu
    sys/              noyau ; compat/ : ce qui diffère (gnu, xnu)
    include/ lib/     en-têtes, bibliothèque
    bin/ sbin/ usr.bin/    commandes ; un sous-dossier gnu/ ou xnu/ quand elles diffèrent
    share/v6/         disques UNIX V6 et programmes ajoutés
    tools/ release/ tests/

Noyau repris de [osx-noyaux](https://github.com/Leo-76/osx-noyaux) /
[POSIX-NOYAU-V1](https://github.com/Leo-76/POSIX-NOYAU-V1). Licence MIT ([LICENSE](LICENSE)).

Le dossier [v7/](v7/) garde les mêmes sources rangées façon UNIX V7.
