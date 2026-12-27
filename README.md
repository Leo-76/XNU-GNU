# XNU-GNU

Deux systèmes côte à côte sur un même CD, choisis dans un menu de démarrage comme dans UNIX V6 / V7.


## Le menu

| Entrée | Effet |
|---|---|
| 1. Démarrer la console | le noyau choisi, avec `sh` (démarre seul après 10 s) |
| 2. Mode sans échec | ne monte pas le disque, ne lit pas `/etc/profile` |
| 3. Console série | la console passe sur le port série (115200 bauds) ; sans port série, elle reste à l'écran |
| 4. GNU/XNU (émulateur PDP-11) | démarre une machine PDP-11/45 émulée avec UNIX V6 : `rkunix`, puis `root` ; Ctrl-E revient au shell du noyau |
| 5. Redémarrer | redémarre la machine |
| 6. Noyau | bascule entre XNU hybride et GNU hybride |
| 7. Options | clavier AZERTY ou QWERTY, messages de démarrage |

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

## GNU/XNU sur PDP-11

`commun/usr/src/cmd/pdp11/` est un émulateur de **machine entière** (processeur 11/45 sans calcul
flottant, mémoire virtuelle, console, horloge, disque RK05), fourni par l'auteur, découpé un fichier
par élément et porté sur ce noyau. Il démarre comme une vraie machine : invite `@`, noyau, login, shell.

**Ce qui vient d'UNIX V6 :** le noyau `rkunix`, le shell, le compilateur `cc`, la bibliothèque C et
toutes les commandes d'origine du disque. **Ce qui est du projet :** l'émulateur, la bannière,
`/etc/motd`, et les commandes `xecho xcat xwc xuname` (style XNU) et `gecho gcat gwc guname`
(style GNU) avec leur petite bibliothèque, écrites en C de 1975 et compilées par le `cc` de V6
(sources sur le disque dans `/usr/source/`).

`unix/v6-origine.rk.gz` est le disque de départ (squoze.net) ; `python3 unix/preparer.py` en fait
une copie avec ces ajouts (`unix/v6-gnu-xnu.rk.gz`). Pour la place, `/usr/sys` (sources du noyau V6)
est retiré de la copie. Le disque est chargé en mémoire : rien n'est conservé quand on quitte.

Dans V6 : `#` efface un caractère, `@` annule la ligne, et `chdir` remplace `cd`.


## Construire, essayer

    ./construire.sh          # build/xnu-gnu.iso (x86_64-elf-gcc + Docker pour GRUB)
    python3 tests/essais.py  # essais sous QEMU
    qemu-system-x86_64 -m 128 -cdrom build/xnu-gnu.iso


## Origine

Le noyau vient de [osx-noyaux](https://github.com/Leo-76/osx-noyaux) /
[POSIX-NOYAU-V1](https://github.com/Leo-76/POSIX-NOYAU-V1) (MIT, même auteur).
Le chargeur, la bibliothèque, le shell et les commandes sont neufs. Licence MIT.
