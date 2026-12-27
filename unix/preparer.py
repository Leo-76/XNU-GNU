#!/usr/bin/env python3
"""Fabrique unix/v6-gnu-xnu.rk.gz a partir d'une COPIE du disque V6 (unix/v6-origine.rk.gz) :
demarre V6 dans l'emulateur sur cette machine, tape les sources a la console, les compile avec
le cc de V6, installe les commandes dans /usr/bin et ecrit la banniere /etc/motd."""
import glob, gzip, os, pty, select, shutil, subprocess, sys, tempfile, time

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
T = tempfile.mkdtemp()
EMU, IMG = os.path.join(T, "pdp11"), os.path.join(T, "rk0")
MOTD = """
  GNU/XNU sur UNIX V6 (PDP-11 emule)
  Commandes au style XNU : xecho xcat xwc xuname
  Commandes au style GNU : gecho gcat gwc guname
  Sources : /usr/source/xnu et /usr/source/gnu
"""


class V6:
    def __init__(self):
        self.pid, self.fd = pty.fork()
        if self.pid == 0:
            os.environ["PDP11_ECRIRE"] = "1"
            os.execv(EMU, ["pdp11", IMG])
        self.sortie = b""

    def lit(self, delai=0.05):
        if select.select([self.fd], [], [], delai)[0]:
            self.sortie += os.read(self.fd, 4096)

    def attend(self, motif, depuis, delai=120):
        fin = time.time() + delai
        while motif not in self.sortie[depuis:]:
            if time.time() > fin:
                sys.exit("V6 ne repond pas : " + self.sortie[-800:].decode(errors="replace"))
            self.lit()

    def tape(self, texte, motif):
        fin = time.time() + 0.15                    # getty et login vident la frappe d'avance
        while time.time() < fin:
            self.lit(0.01)
        n = len(self.sortie)
        for c in texte.encode():
            os.write(self.fd, bytes([c])); time.sleep(0.004); self.lit(0)
        self.attend(motif, n)
        return self.sortie[n:].decode(errors="replace")

    def commande(self, c):
        return self.tape(c + "\r", b"# ")

    def effacer(self, dossier):
        """rm -r de V6 demande confirmation fichier par fichier : repondre y"""
        n = len(self.sortie)
        os.write(self.fd, f"rm -r {dossier}\r".encode())
        fin = time.time() + 300
        while not self.sortie[n:].endswith(b"# "):
            if time.time() > fin:
                sys.exit("rm bloque : " + self.sortie[-400:].decode(errors="replace"))
            self.lit()
            if self.sortie[n:].endswith(b"mode "):
                n = len(self.sortie)
                time.sleep(0.05)
                for c in b"y\r":
                    os.write(self.fd, bytes([c])); time.sleep(0.01)

    def fichier(self, nom, contenu):
        """cat > nom, ligne par ligne (le tampon du terminal de V6 est petit)"""
        self.tape(f"cat > {nom}\r", b"\n")
        for l in contenu.split("\n"):
            # « # » efface et « @ » annule la ligne sur un terminal V6 : les proteger
            self.tape(l.replace("#", "\\#").replace("@", "\\@") + "\r", b"\n")
        self.tape("\x04", b"# ")


def main():
    subprocess.check_call(["cc", "-O2", "-std=gnu11", "-w", "-DSUR_HOTE", "-D_DARWIN_C_SOURCE", "-D_DEFAULT_SOURCE", "-o", EMU,
                           *sorted(glob.glob(R + "/commun/usr/src/cmd/pdp11/*.c"))])
    with gzip.open(R + "/unix/v6-origine.rk.gz") as f, open(IMG, "wb") as g:
        g.write(f.read())
    m = V6()
    m.attend(b"@", len(m.sortie.split(b"quitte")[0]) if b"quitte" in m.sortie else 0)
    m.attend(b"\r\n@", 0)
    m.tape("rkunix\r", b"login:")
    time.sleep(2)
    m.tape("root\r", b"# ")
    m.commande("stty -tabs")
    # /etc/rc monte deux autres disques que la machine emulee n'a pas
    m.fichier("/etc/rc", "rm -f /etc/mtab\n/etc/update")
    m.effacer("/usr/sys")             # sources du noyau V6 : la place manque sur 2 Mo
    m.commande("mkdir /usr/source")
    communs = sorted(glob.glob(R + "/commun/usr/src/pdp11/libc/*/*.c"))
    for cote, p in (("xnu", "x"), ("gnu", "g")):
        d = f"/usr/source/{cote}"
        m.commande("mkdir " + d)
        m.commande("chdir " + d)
        libs = communs + sorted(glob.glob(f"{R}/{cote}/usr/src/pdp11/libc/*/*.c"))
        cmds = sorted(glob.glob(f"{R}/{cote}/usr/src/pdp11/cmd/*.c"))
        for f in libs + cmds:
            m.fichier(os.path.basename(f), open(f).read().rstrip("\n"))
        noms = [os.path.basename(f) for f in libs]
        for f in cmds:
            nom = os.path.basename(f)[:-2]
            s = m.commande(f"cc -s -n {nom}.c " + " ".join(noms))
            s += m.commande(f"mv a.out /usr/bin/{nom}")
            if "rror" in s or "mv:" in s or "Undefined" in s or nom + "?" in s:
                sys.exit(f"{nom} ne compile pas :\n{s}")
            print(nom, "compile par le cc de V6", flush=True)
        m.commande("rm *.o")
    m.commande("chdir /")
    m.fichier("/etc/motd", MOTD.strip("\n"))
    verif = m.commande("xecho essai xnu") + m.commande("guname --all") + m.commande("ls -l /usr/bin/gwc")
    if "essai xnu" not in verif or "style GNU" not in verif or "gwc" not in verif:
        sys.exit("verification : " + verif)
    for _ in range(3):
        m.commande("sync")
    time.sleep(2)
    os.write(m.fd, b"\x05")
    for _ in range(100):
        try:
            m.lit(0.1)
        except OSError:
            break
    os.waitpid(m.pid, 0)
    with open(IMG, "rb") as f, gzip.GzipFile(R + "/unix/v6-gnu-xnu.rk.gz", "wb", mtime=0) as g:
        g.write(f.read())
    shutil.rmtree(T)


main()
