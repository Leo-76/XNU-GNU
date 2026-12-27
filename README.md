# XNU-GNU-Menu

Deux petits systèmes côte à côte sur un même CD, choisis dans un menu de démarrage,
avec les sources rangées un fichier par chose, comme dans UNIX V6 / V7.

**Ce ne sont ni XNU ni GNU.** `xnu/` et `gnu/` *imitent* deux façons de faire.
Aucun code de XNU, Linux, GNU, UNIX V6/V7 ni d'un autre tiers. Le shell `sh` est celui
du projet : ce n'est pas bash. Aucun lien avec Apple ni avec le projet GNU.
GRUB (GPL) est le seul logiciel tiers sur le CD ; il ne sert qu'à charger le menu.

## Le menu

| Entrée | Effet |
|---|---|
| 1. Démarrer la console | le noyau choisi, avec `sh` (démarre seul après 10 s) |
| 2. Mode sans échec | ne monte pas le disque, ne lit pas `/etc/profile` |
| 3. Console série | la console passe sur le port série (115200 bauds) ; sans port série, elle reste à l'écran |
| 4. Redémarrer | redémarre la machine |
| 5. Noyau | bascule entre XNU hybride et GNU hybride |
| 6. Options | clavier AZERTY ou QWERTY, messages de démarrage |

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

## Construire, essayer

    ./construire.sh          # build/xnu-gnu.iso (x86_64-elf-gcc + Docker pour GRUB)
    python3 tests/essais.py  # essais sous QEMU
    qemu-system-x86_64 -m 128 -cdrom build/xnu-gnu.iso

Disque facultatif, monté sur `/disque` : `-drive file=disque.img,format=raw,if=ide`
(une image vierge est formatée ; une image au contenu inconnu est laissée intacte).

## Limites

- Les deux côtés partagent le même noyau : seule l'interface avec les programmes diffère.
- Côté XNU, seuls les numéros et la convention sont imités (programmes ELF, pas Mach-O ;
  `brk`, `getcwd` et d'autres passent par une classe 3 propre au projet).
- Shell réduit : pas de `if`, `for`, `while`, fonctions, `$(...)`, historique ni complétion.
- Commandes réduites aux options usuelles ; `grep` cherche un texte simple.
- Démarrage BIOS seulement (pas UEFI). Essayé sous QEMU uniquement : ni vrai PC,
  ni VirtualBox, ni Parallels, ni UTM.

## Origine

Le noyau vient de [osx-noyaux](https://github.com/Leo-76/osx-noyaux) /
[POSIX-NOYAU-V1](https://github.com/Leo-76/POSIX-NOYAU-V1) (MIT, même auteur).
Le chargeur, la bibliothèque, le shell et les commandes sont neufs. Licence MIT.
