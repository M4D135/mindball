"""Contrat du panorama natif partagé, sans image ni bibliothèque externe."""
from math import isfinite
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

generateur = Path(__file__).resolve().parents[1] / "moteur" / "environnement.py"
pixel = struct.Struct("<4e")
with tempfile.TemporaryDirectory() as dossier:
    dossier = Path(dossier)
    for nom in ("A", "B"):
        subprocess.run([sys.executable, generateur, dossier / nom], cwd=dossier, check=True)
    data = (dossier / "A").read_bytes()
    assert data == (dossier / "B").read_bytes()
    largeur, hauteur = struct.unpack_from("<II", data)
    assert (largeur, hauteur) == (1024, 512)
    assert len(data) == 8 + largeur * hauteur * pixel.size
    valeurs = memoryview(data)[8:]
    max_radiance = 0.
    somme = [0., 0., 0.]
    for r, g, b, a in pixel.iter_unpack(valeurs):
        assert a == 1. and all(isfinite(x) and 0 <= x <= 5 for x in (r, g, b))
        max_radiance = max(max_radiance, r, g, b)
        somme[0] += r
        somme[1] += g
        somme[2] += b
    assert 2. <= max_radiance <= 4.5
    for ligne in range(hauteur):
        i = ligne * largeur
        debut = pixel.unpack_from(valeurs, i * pixel.size)
        fin = pixel.unpack_from(valeurs, (i + largeur - 1) * pixel.size)
        assert max(abs(a - b) for a, b in zip(debut, fin)) <= .06
    moyennes = tuple(round(v / (largeur * hauteur), 3) for v in somme)
    assert all(lo <= moy <= hi for moy, lo, hi in zip(moyennes, (.15, .12, .32), (.35, .29, .55)))
    print("Environnement : génération déterministe, joint continu, RGB linéaire moyen", moyennes)
