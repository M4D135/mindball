"""Contrôle pixel à pixel d'une pose Metal identique, optique seule A/B.

Les PNG natifs sont convertis sans dépendance de paquet par sips (BMP 24).
Usage : python3 ComparerMirage.py trip.png sec.png confort.png confort-sec.png
"""
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def pixels(path, travail):
    subprocess.run(["sips", "-s", "format", "bmp", path, "--out", travail],
                   check=True, stdout=subprocess.DEVNULL)
    contenu = Path(travail).read_bytes()
    debut = struct.unpack_from("<I", contenu, 10)[0]
    largeur, hauteur, plans, bits, compression = struct.unpack_from("<iiHHI", contenu, 18)
    assert contenu[:2] == b"BM" and plans == 1 and bits == 24 and not compression
    pas = (largeur * 3 + 3) & ~3
    return largeur, abs(hauteur), tuple(
        contenu[debut + i * pas:debut + i * pas + largeur * 3]
        for i in (range(abs(hauteur)) if hauteur < 0 else range(hauteur - 1, -1, -1))
    )


def comparer(trip, neutre):
    largeur, hauteur, lignes = trip
    assert (largeur, hauteur) == neutre[:2]
    centre = periph = contenu = 0
    for y, (a, b) in enumerate(zip(lignes, neutre[2])):
        ry = (y + .5) / hauteur - .5
        for x in range(largeur):
            rayon = math.hypot(((x + .5) / largeur - .5) * 1.05, ry)
            i = x * 3
            ecart = max(abs(a[i+j] - b[i+j]) for j in range(3))
            if rayon < .299:
                centre += ecart > 0
            elif rayon > .440:
                periph += ecart >= 20
                contenu += 1
    assert not centre and periph >= .08 * contenu, (centre, periph, contenu)
    print(f"Centre : {centre} pixel(s) modifié(s). Bordure : {periph}/{contenu} pixels avec un écart ≥20/255.")


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as dossier:
        mesures = tuple(pixels(p, str(Path(dossier) / "current.bmp")) for p in sys.argv[1:])
        assert len(mesures) == 4
        comparer(*mesures[:2])
        assert mesures[2] == mesures[3], "Le confort doit couper l'effet optique au bit près."
        print("Confort : pixel à pixel strictement identique avec et sans option d'écran.")
