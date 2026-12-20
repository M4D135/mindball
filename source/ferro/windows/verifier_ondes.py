"""Conserver les pixels WARP en PNG et mesurer les paires à pose identique."""

import csv
import math
import struct
import sys
import zlib
from pathlib import Path

W, H = 1100, 690


def bloc(nom, donnees):
    return struct.pack(">I", len(donnees)) + nom + donnees + struct.pack(">I", zlib.crc32(nom + donnees))


def convertir(fichier, sortie):
    # win::Moteur::couleurs produit un BMP BGRA, première ligne en haut.
    bmp = fichier.read_bytes()
    signature, taille, _, _, debut = struct.unpack_from("<2sIHHI", bmp)
    entete = struct.unpack_from("<IiiHHI", bmp, 14)
    if (signature != b"BM" or entete != (40, W, -H, 1, 32, 0)
            or len(bmp) != taille or taille != debut + 4 * W * H):
        raise ValueError(f"Capture non conforme {fichier}")
    rgb = bytearray(W * H * 3)
    for i in range(3):
        rgb[i::3] = bmp[debut + 2 - i::4]
    ligne = W * 3
    brut = b"".join(b"\x00" + rgb[i:i + ligne] for i in range(0, len(rgb), ligne))
    png = (b"\x89PNG\r\n\x1a\n" + bloc(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
           + bloc(b"IDAT", zlib.compress(brut, 3)) + bloc(b"IEND", b""))
    (sortie / fichier.with_suffix(".png").name).write_bytes(png)
    return rgb


def mesurer(a, b, origine):
    modifies = maxi = proche = haut = plafond = sol = 0
    xmin, ymin, xmax, ymax = W, H, -1, -1
    distances = []
    if a != b:
        for i in range(0, len(a), 3):
            if a[i] == b[i] and a[i+1] == b[i+1] and a[i+2] == b[i+2]:
                continue
            delta = max(abs(a[i] - b[i]), abs(a[i+1] - b[i+1]), abs(a[i+2] - b[i+2]))
            modifies += 1
            maxi = max(maxi, delta)
            if delta < 8:
                continue
            y, x = divmod(i // 3, W)
            xmin, xmax = min(xmin, x), max(xmax, x)
            ymin, ymax = min(ymin, y), max(ymax, y)
            rayon = math.hypot(x + .5 - origine[0], y + .5 - origine[1])
            distances.append(rayon)
            proche += rayon <= 70
            haut += 480 <= x < 620 and 205 <= y < 300
            plafond += 750 <= x < 950 and 40 <= y < 90
            sol += 650 <= x < 775 and 530 <= y < 640
    distances.sort()
    n = len(distances)
    quantiles = [f"{distances[(p * n - 1) // 100]:.1f}" if n else "0.0" for p in (50, 95)]
    return [modifies, n, maxi, proche, haut, plafond, sol, *quantiles, xmin, ymin, xmax, ymax]


def verifier(racine, sortie):
    lignes = (racine / "ondes.log").read_text(encoding="utf-8").splitlines()
    if not (lignes and lignes[0].startswith("D3D_DRIVER_TYPE_WARP ") and
            any(s.startswith("DXGI vendeur=") for s in lignes) and lignes[-1] == "OK 58 captures WARP"):
        raise ValueError("Reçu Direct3D incomplet")
    origines = {}
    for ligne in lignes:
        if ligne.startswith("Projection "):
            _, scene, vue, x, y = ligne.split()
            origines[scene, vue] = (float(x), float(y))
    erreurs = []
    with (sortie / "ondes.csv").open("w", newline="", encoding="utf-8") as rapport:
        csvout = csv.writer(rapport)
        csvout.writerow("scenario,ms,vue,comparaison,modifies,delta8,max,rx70,haut_bloc,plafond,sol,d50,d95,xmin,ymin,xmax,ymax".split(","))
        for scene in ("Mur", "Porte", "Obstacle"):
            for temps in (0, 60, 140, 260, 450, 1000, 1200, -260):
                ms = abs(temps)
                vue = "Confort" if temps < 0 else "Normal"
                nom = f"Onde-{scene}-" + ("Confort-" if temps < 0 else "") + f"{ms:04d}-"

                def lire(suffixe):
                    return convertir(racine / (nom + suffixe + ".bmp"), racine)

                def comparer(genre, a, b, identiques=False, visible=False):
                    valeurs = mesurer(a, b, origines[scene, vue])
                    csvout.writerow([scene, ms, vue, genre, *valeurs])
                    print(nom + genre, "modifiés", valeurs[0], "delta8", valeurs[1], "max", valeurs[2])
                    if (identiques and valeurs[0]) or (visible and not valeurs[1]):
                        erreurs.append(nom + genre)

                actif, temoin = lire("active"), lire("temoin")
                comparer("front", actif, temoin, temps in (-260, 1200), ms in (60, 140))
                if scene != "Mur" and ms in (60, 140):
                    plat, nul = lire("plat"), lire("plat-temoin")
                    comparer("relief", actif, plat, visible=True)
                    comparer("bruit", temoin, nul, identiques=True)
                    comparer("couleur", plat, nul, visible=True)
                    if scene == "Obstacle":
                        comparer("visibilite", actif, lire("sans-obstacle"), visible=True)
    if erreurs:
        raise RuntimeError("Écarts de rendu inattendus " + ", ".join(erreurs))


if __name__ == "__main__":
    verifier(Path(sys.argv[1]), Path(sys.argv[2]))
