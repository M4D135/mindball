"""Prépare le bytecode Direct3D 11 du paquet Windows, en dehors du jeu."""
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from pathlib import Path
import argparse
import json
import struct
import subprocess
import time

from convertir import variantes_dx

# Correspondance des options avec d3dcompiler.h et CacheDX.hpp, cible x64.
OPTIONS = {"/O1": 0, "/Od": 4, "/O2": 0xc000}


def texte(s):
    b = s.encode("utf-8") + b"\0" if s is not None else b""
    return struct.pack("<Q", len(b)) + b


def cle(source, entree, profil, option, macros):
    e = sha256(texte("Trip SM5 1") + struct.pack("<II", OPTIONS[option], 0))
    e.update(texte(entree) + texte(profil))
    for nom, valeur in macros.items():
        e.update(texte("TRIP_" + nom) + texte(str(valeur)))
    e.update(texte(None))
    e.update(source.read_bytes())
    return e.digest()


def choix(nom):
    if nom == "voileSommet":
        # Le couloir et la perception n'utilisent pas les mêmes options.
        yield "/O2", {}
    if nom == "surface":
        for m in variantes_dx(nom):
            if m:
                yield "/Od" if m["kLieuGenre"] else "/O1", m
    elif nom == "voilePresences":
        for m in variantes_dx(nom):
            if "kEnferVariante" in m:
                astral = int(m["kSansChair"]) and int(m["kSansGouffre"])
                yield "/O1" if astral else "/Od", m
    elif nom.startswith("garde") or nom in ("perceptionImage", "pc_historique"):
        yield "/O2", {}
    else:
        yield "/O1", {}


def programmes(racine):
    spec = json.loads((racine / "programmes.json").read_text(encoding="utf-8"))
    if len(spec) != 79 or not {"plateauSommet.hlsl", "plateauPixel.hlsl", "raccordImage.hlsl"} <= spec.keys():
        raise ValueError("Le manifeste HLSL a changé")
    # Répartir séparément les familles les plus longues à compiler.
    groupes = {}
    for chemin, f in sorted(spec.items()):
        n = f["entree"]
        groupe = n if n in ("surface", "voilePresences", "rcPixel") else "autres"
        for op, m in choix(n):
            groupes.setdefault(groupe, []).append((racine / chemin, n, f["profil"], op, m))
    for g, items in groupes.items():
        if g == "surface":
            items.sort(key=lambda i: i[-1]["kLieuQuitte"])
        yield from enumerate(items)


def liste_native(racine, selection):
    """Liste indépendante des chemins du poste qui prépare le jeu."""
    for source, entree, profil, op, macros in selection:
        nom = source.relative_to(racine).as_posix()
        ident = cle(source, entree, profil, op, macros)
        termes = [ident.hex(), nom, entree, profil, str(OPTIONS[op])]
        for k, v in macros.items():
            termes.extend([k, str(v)])
        if any(not x.isascii() or len(x.split()) != 1 or x.strip() != x for x in termes):
            raise ValueError(f"Champ invalide pour Preparer.exe : {termes}")
        yield " ".join(termes) + "\n"


def traiter(p, fxc, verifier):
    source, entree, profil, op, m = p
    ident = cle(*p)
    fichier = source.parent / "Prepares" / (ident.hex() + ".dxbc")
    if verifier:
        data = fichier.read_bytes()
        code = data[:-32]
        if (len(code) < 32 or code[:4] != b"DXBC" or len(code) > 32*1024*1024
                or struct.unpack_from("<I", code, 24)[0] != len(code)
                or not 0 < struct.unpack_from("<I", code, 28)[0] <= (len(code) - 32) // 4
                or data[-32:] != sha256(ident + code).digest()):
            raise ValueError(f"Programme préparé invalide : {fichier}")
        return len(code)
    fichier.parent.mkdir(parents=True, exist_ok=True)
    t = time.monotonic()
    args = [fxc, "/nologo", op, "/E", entree, "/T", profil, "/Fo", str(fichier)]
    args.extend(f"/DTRIP_{k}={v}" for k, v in m.items())
    p = subprocess.run([*args, str(source)], capture_output=True, timeout=360)
    if p.returncode:
        messages = (p.stdout + p.stderr).decode("utf-8", "replace")
        print("\n".join(l for l in messages.splitlines() if "error" in l)[:1500])
        raise RuntimeError(f"Échec FXC : {source} {m}")
    code = fichier.read_bytes()
    fichier.write_bytes(code + sha256(ident + code).digest())
    print(f"{entree} {op} {m} {len(code)} octets en {time.monotonic()-t:.2f} s", flush=True)
    return len(code)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("racine", type=Path)
    parser.add_argument("--fxc", default="fxc.exe")
    parser.add_argument("--lot", type=int, default=0)
    parser.add_argument("--lots", type=int, default=1)
    parser.add_argument("--verifier", action="store_true")
    parser.add_argument("--inventaire", action="store_true")
    parser.add_argument("--liste-native", type=Path, help="Créer une liste pour Preparer.exe")
    opts = parser.parse_args()
    if not 0 <= opts.lot < opts.lots:
        parser.error("Numéro de lot invalide")
    selection = [p for i, p in programmes(opts.racine) if i % opts.lots == opts.lot]
    if opts.liste_native:
        opts.liste_native.write_text("".join(liste_native(opts.racine, selection)), encoding="ascii")
        return
    if opts.inventaire:
        print(len(selection), "programmes", len({cle(*p) for p in selection}), "empreintes")
        return
    with ThreadPoolExecutor(max_workers=2) as pool:
        n = sum(pool.map(lambda p: traiter(p, opts.fxc, opts.verifier), selection))
    print(len(selection), "programmes vérifiés" if opts.verifier else "programmes construits", n, "octets")


if __name__ == "__main__":
    main()
