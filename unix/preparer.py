#!/usr/bin/env python3
"""Prepare les racines V6 et V7 du CD : deplie les archives, compile les programmes PDP-11 du
projet avec le cc d'epoque (dans l'emulateur, sur cette machine), puis ecrit build/unix.arc."""
import glob, os, shutil, struct, subprocess, sys, tarfile

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
B = os.path.join(R, "build")
EMU = os.path.join(B, "pdp11-hote")


def main():
    os.makedirs(B, exist_ok=True)
    src = sorted(glob.glob(os.path.join(R, "commun/usr/src/cmd/pdp11/*.c")))
    subprocess.check_call(["cc", "-O2", "-std=c11", "-w", "-DSUR_HOTE", "-D_DEFAULT_SOURCE", "-D_DARWIN_C_SOURCE", "-o", EMU, *src])
    arc = bytearray()

    def ajoute(chemin, mode, donnees):
        nom = chemin.encode() + b"\0"
        arc.extend(struct.pack("<IHH", len(donnees), mode, len(nom)))
        arc.extend(nom + b"\0" * (-len(nom) % 4) + donnees + b"\0" * (-len(donnees) % 4))

    for v in ("6", "7"):
        d = os.path.join(B, "v" + v)
        shutil.rmtree(d, ignore_errors=True)
        with tarfile.open(os.path.join(R, f"unix/v{v}-racine.tar.gz")) as t:
            t.extractall(d, filter="tar") if hasattr(tarfile, "tar_filter") else t.extractall(d)
        os.makedirs(os.path.join(d, "tmp"), exist_ok=True)
        os.makedirs(os.path.join(d, "usr/bin"), exist_ok=True)
        for cote, p in (("xnu", "x"), ("gnu", "g")):
            lib = sorted(glob.glob(f"{R}/commun/usr/src/pdp11/libc/*/*.c") + glob.glob(f"{R}/{cote}/usr/src/pdp11/libc/*/*.c"))
            for cmd in sorted(glob.glob(f"{R}/{cote}/usr/src/pdp11/cmd/*.c")):
                nom = os.path.basename(cmd)[:-2]
                for f in (cmd, *lib):
                    shutil.copy(f, os.path.join(d, "tmp"))
                args = ["cc", "-s", "-n", nom + ".c"] + [os.path.basename(f) for f in lib]
                script = "cd /tmp\n" if v == "7" else "chdir /tmp\n"
                script += " ".join(args) + "\n" + f"mv a.out {nom}\n"
                r = subprocess.run([EMU] + (["-6"] if v == "6" else []) + [d, "/bin/sh"], input=script.encode(),
                                   capture_output=True, timeout=120)
                binaire = os.path.join(d, "tmp", nom)
                if not os.path.exists(binaire):
                    sys.exit(f"V{v} : {nom} ne compile pas\n{(r.stdout + r.stderr).decode(errors='replace')}")
                shutil.move(binaire, os.path.join(d, "usr/bin", nom))
                os.chmod(os.path.join(d, "usr/bin", nom), 0o755)
        for f in glob.glob(os.path.join(d, "tmp", "*")):
            os.remove(f)
        for racine, dossiers, fichiers in os.walk(d):
            dossiers.sort()
            rel = "/v" + v + racine[len(d):]
            ajoute(rel, 0o40777 if rel.endswith("/tmp") else 0o40755, b"")
            for f in sorted(fichiers):
                c = os.path.join(racine, f)
                if os.path.isfile(c) and not os.path.islink(c):
                    ajoute(f"{rel}/{f}", 0o100000 | (os.stat(c).st_mode & 0o777), open(c, "rb").read())
        print(f"V{v} : programmes du projet compiles par le cc de V{v}")
    ajoute("", 0, b"")
    open(os.path.join(B, "unix.arc"), "wb").write(arc)


main()
