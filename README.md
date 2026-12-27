# XNU-GNU

Deux systèmes côte à côte sur un même CD, choisis dans un menu de démarrage comme dans UNIX V6 / V7.


## Le menu

| Entrée | Effet |
|---|---|
| 1. Démarrer la console | le noyau choisi, avec `sh` (démarre seul après 10 s) |
| 2. Mode sans échec | ne monte pas le disque, ne lit pas `/etc/profile` |
| 3. Console série | la console passe sur le port série (115200 bauds) ; sans port série, elle reste à l'écran |
| 4. UNIX V6/GNU/XNU | le `sh` d'UNIX V6 sous l'émulateur PDP-11 ; Ctrl-D revient au shell du noyau |
| 5. UNIX V7/GNU/XNU | de même avec UNIX V7 |
| 6. Redémarrer | redémarre la machine |
| 7. Noyau | bascule entre XNU hybride et GNU hybride |
| 8. Options | clavier AZERTY ou QWERTY, messages de démarrage |

L'invite du shell est `XNU# ` ou `GNU# ` selon le noyau (`$ ` en mode sans échec).

Flèches ou chiffre pour choisir, Entrée pour démarrer, Espace pour la pause.
Le noyau n'utilise qu'un processeur, dans tous les modes.

## Les sources

L'arborescence reprend les **noms de dossiers** d'UNIX V7 (`usr/sys`, `usr/src/cmd`,
`usr/src/libc`, `usr/include`) ; V6 nommait `ken/` et `dmr/` ce que V7 appelle `sys/` et `dev/`.
Seuls le rangement et les noms viennent de là : aucune ligne de code UNIX.

`commun/` contient ce qui est identique ; `xnu/` et `gnu/` ont la même forme et ne contiennent
que ce qui diffère.

    commun/usr/
      include/          abi.h, libc.h
      sys/sys/          noyau : démarrage, mémoire, processus, fichiers, appels
      sys/dev/          pilotes : terminal, disque ATA, système de fichiers du disque
      sys/h/            en-têtes du noyau
      sys/conf/         script de liaison du noyau
      sys/boot/         chargeur à menu (ajout du projet)
      src/cmd/          une commande par fichier ; sh/ pour le shell
      src/libc/csu/     démarrage des programmes (crt0)
      src/libc/gen/     chaînes, mémoire, environnement, exec
      src/libc/stdio/   affichage
      src/libc/sys/     un fichier par appel système
    xnu/usr/ et gnu/usr/
      include/          appel.h (et numeros.h côté XNU)
      sys/sys/          entrée des appels (et mach.c côté XNU)
      sys/h/            nom.h
      src/cmd/          les commandes propres à ce côté
      src/libc/sys/     fork, pipe, retour de signal

| Différence | `gnu/` | `xnu/` |
|---|---|---|
| numéro d'appel | numéro Linux x86_64 | classe + numéro BSD de XNU |
| erreur | `-errno` dans rax | retenue levée, errno BSD |
| `fork` dans l'enfant | rax = 0 | rdx = 1 |
| `pipe` | tableau écrit en mémoire | rax et rdx |
| traps Mach (`mach`) | non | oui, très réduits |
| commandes | `--help`, `--version`, options longues | options courtes, `usage:` |

## UNIX V6 et V7

`commun/usr/src/cmd/pdp11/` est l'émulateur PDP-11 du projet (mode utilisateur seulement), repris
de Leo-76/Emulateur-PDP11, porté sur ce noyau, avec un mode V6 ajouté. Il n'émule ni disque ni
machine : les appels système de V6/V7 sont traduits vers le noyau du projet. Les fichiers
sont copiés en mémoire dans `/v6` et `/v7` à chaque démarrage (rien n'est conservé).

Les commandes `xecho xcat xwc xuname` (style XNU) et `gecho gcat gwc guname` (style GNU), dans
`xnu/usr/src/pdp11/` et `gnu/usr/src/pdp11/`, avec leur petite bibliothèque, sont des **programmes
UNIX** écrits en C ancien et compilés à la construction par le `cc` de V6 et celui de V7.




## Construire, essayer

    ./construire.sh          # build/xnu-gnu.iso (x86_64-elf-gcc + Docker pour GRUB)
    python3 tests/essais.py  # essais sous QEMU
    qemu-system-x86_64 -m 128 -cdrom build/xnu-gnu.iso


## Origine

Le noyau vient de [osx-noyaux](https://github.com/Leo-76/osx-noyaux) /
[POSIX-NOYAU-V1](https://github.com/Leo-76/POSIX-NOYAU-V1) (MIT, même auteur).
Le chargeur, la bibliothèque, le shell et les commandes sont neufs. Licence MIT.
