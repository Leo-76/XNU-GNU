#!/usr/bin/env python3
"""Essaie chaque entree du menu depuis le CD, sous QEMU : clavier PS/2 (sendkey), ecran VGA
(memoire 0xB8000) et port serie. Usage : python3 tests/essais.py [build/xnu-gnu.iso]"""
import os, re, shutil, socket, subprocess, sys, tempfile, time

RACINE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(RACINE, "build/xnu-gnu.iso"))
CAPTURES = os.path.join(RACINE, "captures")
TOUCHES = {" ": "spc", "\n": "ret", "-": "6", "/": "shift-dot", ".": "shift-comma"}   # AZERTY
resultats = []


def verifie(nom, ok):
    resultats.append(ok)
    print("OK   " if ok else "ECHEC", nom, flush=True)


class Machine:
    def __init__(self, disque=None):
        self.d = tempfile.mkdtemp()
        cmd = ["qemu-system-x86_64", "-m", "128", "-cdrom", ISO, "-boot", "d", "-display", "none",
               "-serial", "unix:s,server,nowait", "-monitor", "unix:m,server,nowait"]
        if disque:
            cmd += ["-drive", f"file={disque},format=raw,if=ide,index=0"]
        self.q = subprocess.Popen(cmd, cwd=self.d)
        ici = os.getcwd(); os.chdir(self.d)       # chemins de socket courts
        self.s, self.m = self.branche("s"), self.branche("m")
        os.chdir(ici)
        self.serie = b""
        self.moniteur_lit()

    def branche(self, nom):
        for _ in range(100):
            try:
                s = socket.socket(socket.AF_UNIX); s.connect(nom); s.settimeout(0.1); return s
            except OSError:
                time.sleep(0.05)
        raise RuntimeError("QEMU ne repond pas")

    def moniteur_lit(self):
        t, fin = b"", time.time() + 5
        while b"(qemu) " not in t and time.time() < fin:
            try: t += self.m.recv(65536)
            except OSError: pass
        return t.decode(errors="replace")

    def moniteur(self, c):
        self.m.sendall(c.encode() + b"\n"); return self.moniteur_lit()

    def lit(self):
        try: self.serie += self.s.recv(65536)
        except OSError: pass

    def texte(self, depuis=0):
        return re.sub(r"\x1b\[[0-9;]*[A-Za-z]", "", self.serie[depuis:].decode(errors="replace")).replace("\r", "")

    def attend(self, motif, depuis=0, delai=40):
        fin = time.time() + delai
        while time.time() < fin:
            if motif in self.texte(depuis): return True
            self.lit()
        return False

    def pause(self, s):
        fin = time.time() + s
        while time.time() < fin: self.lit()

    def envoie(self, t):                       # par le port serie
        n = len(self.serie); self.s.sendall(t.encode()); return n

    def commande(self, c, invite="# "):
        n = self.envoie(c + "\n")
        self.attend(c, n)
        fin = time.time() + 30                 # l'invite, puis plus rien pendant 0,7 s
        while time.time() < fin:
            if not self.texte(n).endswith(invite): self.lit(); continue
            l = len(self.serie); self.pause(0.7)
            if len(self.serie) == l: break
        return self.texte(n)[len(c) + 1:]

    def touches(self, *t):                     # clavier PS/2
        for k in t:
            self.moniteur("sendkey " + k); self.pause(0.15)

    def tape(self, chaine):
        self.touches(*[TOUCHES.get(c, "q" if c == "a" else "a" if c == "q" else "z" if c == "w" else "w" if c == "z" else c) for c in chaine])

    def ecran(self):
        mots = []
        for l in self.moniteur("xp /2000hx 0xb8000").split("\n"):
            if re.match(r"^[0-9a-f]+:", l):
                mots += [int(x, 16) for x in l.split(":", 1)[1].split()]
        car = [bytes([m & 255 if m & 255 >= 32 else 32]).decode("cp437") for m in mots]
        return "\n".join("".join(car[i:i + 80]).rstrip() for i in range(0, len(car), 80))

    def capture(self, nom):
        os.makedirs(CAPTURES, exist_ok=True)
        self.moniteur(f"screendump {CAPTURES}/{nom}.ppm"); self.pause(0.5)

    def fin(self):
        if self.q.poll() is None: self.q.kill()
        self.q.wait(); shutil.rmtree(self.d, ignore_errors=True)


def au_menu(m):
    return m.attend("[Espace]")


def session_cote(cote, m):
    """Sur un shell ouvert : commandes du cote."""
    nom = cote.upper()
    s = m.commande("essai")
    verifie(f"{nom} : essais d'ABI 6/6", f"ABI {nom} : 6/6" in s)
    verifie(f"{nom} : uname", f"{nom}-hybride noyau 1.0 facon-{cote} x86_64" in m.commande("uname -a"))
    s = m.commande("echo un deux trois | wc -w > /tmp/n ; cat /tmp/n")
    verifie(f"{nom} : tube, redirection, liste", re.search(r"^ *3\n", s, re.M) is not None)
    verifie(f"{nom} : variables, $?, && ||", "A=bon s=1 non" in m.commande("A=bon; false; echo A=$A s=$? ; false && echo oui || echo non").replace("\n", " "))
    s = m.commande("mkdir /tmp/d; cd /tmp/d; touch b a; echo *; cp /etc/motd m; mv m n; ln n l; grep Bienvenue l; rm a b n l; cd /; rmdir /tmp/d; echo fin-$?")
    verifie(f"{nom} : fichiers et jokers", "a b\n" in s and "Bienvenue" in s and "fin-0" in s)
    s = m.commande("sleep 30 & ps")
    verifie(f"{nom} : fond et ps", "sleep" in s and "init" in s)
    n = m.envoie("sleep 30\n"); m.pause(1); m.envoie("\x03"); m.pause(1)
    verifie(f"{nom} : Ctrl-C interrompt", "apres-130" in m.commande("echo apres-$?"))
    s = m.commande("aide; env; head -n 1 /etc/motd; id; cat /etc/profile")
    verifie(f"{nom} : aide, env, head, id", f"Cote {nom}-hybride" in s and "PATH=/bin" in s and "uid=0" in s)
    if cote == "xnu":
        verifie("XNU : traps Mach", "message recu : bonjour par mach_msg" in m.commande("mach"))
        verifie("XNU : ls -lF a la BSD", "total" in m.commande("ls -lF /etc") and "bin/" in m.commande("ls -F /"))
        verifie("XNU : pas d'option longue", "usage:" in m.commande("ls --all /etc"))
    else:
        verifie("GNU : --help et --version", "Usage: ls" in m.commande("ls --help") and "pas un outil GNU" in m.commande("cat --version"))
        verifie("GNU : ls --all -l", " motd" in m.commande("ls --all -l /etc"))
        verifie("GNU : pas de commande mach", "introuvable" in m.commande("mach"))


def demarre(m, cote, touches_menu=()):
    au_menu(m)
    if cote == "gnu": m.touches("6")
    n = len(m.serie)
    m.touches(*touches_menu, "ret")
    return n


with tempfile.TemporaryDirectory() as dd:
    disque = os.path.join(dd, "disque.img")
    with open(disque, "wb") as f: f.truncate(16 << 20)

    # 1. le menu, puis « Demarrer la console » sur chaque noyau
    for cote in ("xnu", "gnu"):
        m = Machine(disque)
        try:
            au_menu(m)
            if cote == "xnu":
                e = m.ecran(); m.capture("menu")
                verifie("menu : titre et sept choix", all(x in e for x in ("Chargeur de démarrage XNU / GNU", "1. Démarrer la console", "[Entrée]",
                        "2. Mode sans échec", "3. Console série", "4. GNU/XNU (émulateur PDP-11)", "5. Redémarrer", "6. XNU hybride", "7. Options de démarrage")))
                m.touches("spc"); m.pause(12)
                verifie("menu : Espace met en pause (12 s sans demarrer)", "En pause" in m.ecran())
                m.touches("down", "down", "up")
                verifie("menu : les fleches deplacent", "2. Mode sans" in m.texte() and b"\x1b[7m2. Mode" in m.serie)
                m.touches("up")
            else:
                m.touches("6"); e = m.ecran()
                verifie("menu : 6 passe au noyau GNU, retour sur l'entree 1", "6. GNU hybride (2 sur 2)" in e and re.search(r"1\. Démarrer la console +\[Entrée\]", e) is not None)
            n = len(m.serie); m.touches("ret")
            verifie(f"{cote.upper()} : entree 1, console", m.attend(f"{cote.upper()}# ", n))
            m.capture("console-" + cote)
            m.tape("echo clavier\n"); m.pause(1)
            verifie(f"{cote.upper()} : clavier AZERTY et ecran VGA", "\nclavier\n" in m.ecran())
            session_cote(cote, m)
            m.commande("echo garde-" + cote + " > /disque/note-" + cote)
            verifie(f"{cote.upper()} : disque monte en mode normal", "garde-" + cote in m.commande("cat /disque/note-" + cote))
            m.envoie("arret\n")
            try: m.q.wait(15)
            except subprocess.TimeoutExpired: pass
            verifie(f"{cote.upper()} : arret eteint la machine", m.q.poll() is not None)
        finally:
            m.fin()

    # 2. mode sans echec, 3. console serie, sur chaque noyau
    for cote in ("xnu", "gnu"):
        nom = cote.upper()
        m = Machine(disque)
        try:
            n = demarre(m, cote, ("2",))
            verifie(f"{nom} : entree 2, sans echec", m.attend("mode sans echec", n) and m.attend("$ ", n))
            s = m.commande("env; ls /disque; uname -s", "$ ")
            verifie(f"{nom} : sans echec = pas de disque ni de profil", "SANS_ECHEC=1" in s and "PS1" not in s and "introuvable" in s and f"{nom}-hybride" in s)
        finally:
            m.fin()
        m = Machine()
        try:
            n = demarre(m, cote, ("3",))
            verifie(f"{nom} : entree 3, shell sur le port serie", m.attend(f"{cote.upper()}# ", n))
            m.commande("echo seulement-serie")
            e = m.ecran()
            verifie(f"{nom} : l'ecran ne montre que l'avis", "Console sur le port serie" in e and "seulement-serie" not in e)
        finally:
            m.fin()

    # 4. GNU/XNU : la machine PDP-11 et son UNIX V6, sur chaque noyau
    for cote in ("xnu", "gnu"):
        qui = f"PDP-11 sur {cote.upper()}"
        m = Machine()

        def v6(ligne, motif="# ", delai=180):
            """frappe lente : V6 jette la frappe d'avance"""
            m.pause(0.4); n = len(m.serie)
            for c in ligne + "\r":
                m.envoie(c); m.pause(0.03)
            ok = m.attend(motif, n, delai)
            return m.texte(n) if ok else "PAS DE REPONSE " + m.texte(n)

        try:
            n = demarre(m, cote, ("4",))
            verifie(f"{qui} : entree 4, banniere GNU/XNU et invite @", m.attend("GNU/XNU sur PDP-11", n) and m.attend("\n@", n))
            verifie(f"{qui} : le noyau V6 demarre", "login:" in v6("rkunix", "login:"))
            s = v6("root")
            verifie(f"{qui} : login root et /etc/motd", "GNU/XNU sur UNIX V6" in s)
            verifie(f"{qui} : ls de V6", "rkunix" in v6("ls /"))
            s = v6("xecho un deux trois > /tmp/f") + v6("xcat -n /tmp/f") + v6("xwc /tmp/f") + v6("xuname -a")
            verifie(f"{qui} : commandes style XNU", "1\tun deux" in s.replace("     1  ", "     1\t") or "1\tun deux" in s)
            verifie(f"{qui} : wc et uname XNU", re.search(r"1 +3 +14 /tmp/f", s) is not None and "style XNU" in s)
            verifie(f"{qui} : usage a la BSD", "usage: xcat" in v6("xcat -z /tmp/f"))
            s = v6("gwc /tmp/f") + v6("guname --all") + v6("gecho --version") + v6("gcat --number /tmp/f")
            verifie(f"{qui} : commandes style GNU", "1 3 14" in s and "style GNU" in s and "pas un outil GNU" in s and "un deux trois" in s)
            v6("chdir /usr/source/xnu")
            v6("cc xecho.c egal.c longu.c ecrire.c nombre.c usage.c")
            s = v6("a.out refait")
            verifie(f"{qui} : le cc de V6 recompile xecho", re.search(r"\nrefait *\n", s) is not None and "Can't find" not in m.texte(n))
            if cote == "xnu":
                e = m.ecran(); m.capture("pdp11")
                verifie(f"{qui} : visible a l'ecran VGA", "refait" in e)
                n = len(m.serie); m.tape("date\n")
                verifie(f"{qui} : clavier PS/2 dans V6 (date)", re.search(r"[A-Z][a-z][a-z] [A-Z][a-z][a-z] ", m.texte(n) if m.attend("# ", n, 60) else "") is not None)
            n = m.envoie("\x05")
            verifie(f"{qui} : Ctrl-E revient au noyau", m.attend("Retour au shell du noyau", n) and m.attend(f"{cote.upper()}# ", n))
        finally:
            m.fin()

    # 6. redemarrer ; compte a rebours ; 6. options
    m = Machine()
    try:
        au_menu(m); n = len(m.serie); m.touches("5")
        verifie("5 seul choisit sans valider", "Démarrage XNU" not in m.texte(n) and "En pause" in m.texte(n))
        n = len(m.serie); m.touches("ret")
        verifie("entree 5 : redemarre et revient au menu", m.attend("Démarrage dans 10 s", n))
        verifie("sans touche : demarre tout seul la console XNU", m.attend("XNU# ", n, 30))
    finally:
        m.fin()
    with open(disque, "r+b") as f: f.truncate(16 << 20)
    m = Machine(disque)
    try:
        au_menu(m); m.touches("7")
        verifie("entree 7 : options", "1. Clavier : AZERTY" in m.ecran())
        m.touches("1", "2")
        e = m.ecran(); m.capture("options")
        verifie("options : QWERTY, messages coupes", "Clavier : QWERTY" in e and "noyau : non" in e)
        m.touches("esc"); n = len(m.serie); m.touches("ret")
        m.attend("XNU# ", n)
        verifie("messages du noyau coupes", "[noyau]" not in m.texte(n))
        m.touches("e", "c", "h", "o", "spc", "q", "a", "z", "w", "ret"); m.pause(1)
        verifie("clavier QWERTY", "\nqazw\n" in m.ecran())
    finally:
        m.fin()

print("essais : %d/%d" % (sum(resultats), len(resultats)))
sys.exit(0 if all(resultats) else 1)
