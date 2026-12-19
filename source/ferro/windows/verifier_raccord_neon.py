"""Vérifie deux paires WARP sans extrapoler une performance matérielle."""
import sys
from pathlib import Path
from comparer_captures import lire

racine = Path(sys.argv[1])
echoue = []
for chapitre in ("Observatoire", "Vortex"):
    (w, h), temoin = lire(racine / f"{chapitre}-temoin.bmp")
    taille, candidat = lire(racine / f"{chapitre}-candidat.bmp")
    assert (w, h) == taille == (1100, 690)
    for name, reference in (("temoin", temoin), ("candidat", candidat)):
        fichier = racine / f"{chapitre}-{name}-bis.bmp"
        shape, seconde = lire(fichier)
        assert shape == (w, h)
        identique = reference == seconde
        print(f"{chapitre} A/A {name} : {'identique octet pour octet' if identique else 'différent'}")
        if not identique:
            echoue.append(f"{chapitre} A/A {name} instable")
    significatifs = centre = cadre_strict = crete = touches = 0
    for y in range(h):
        for x in range(w):
            i = (y*w+x)*3
            ecart = max(abs(temoin[i+c]-candidat[i+c]) for c in range(3))
            if ecart:
                touches += 1
                significatifs += ecart >= 8
                centre += w*.33 < x < w*.67 and h*.25 < y < h*.75
                if w*.30 < x < w*.70 and h*.25 < y < h*.75:
                    cadre_strict += 1
                    crete = max(crete, ecart)
    print(f"{chapitre} A/B : {touches} pixels modifiés, {significatifs} >=8/255, centre strict {cadre_strict} (maximum {crete}/255), sous-zone diagnostique {centre}.")
    if significatifs < 100:
        echoue.append(f"{chapitre}: aucune différence utile visible dans les rails")
    if cadre_strict:
        echoue.append(f"{chapitre}: différence indésirable dans la zone de visée stricte")
if echoue:
    raise SystemExit("; ".join(echoue))
