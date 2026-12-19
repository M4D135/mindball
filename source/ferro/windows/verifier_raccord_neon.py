"""Vérifie deux paires WARP sans extrapoler une performance matérielle."""
import sys
from pathlib import Path
from comparer_captures import lire

racine = Path(sys.argv[1])
for chapitre in ("Observatoire", "Vortex"):
    (w, h), temoin = lire(racine / f"{chapitre}-temoin.bmp")
    taille, candidat = lire(racine / f"{chapitre}-candidat.bmp")
    assert (w, h) == taille == (1100, 690)
    significatifs = centre = touches = 0
    for y in range(h):
        for x in range(w):
            i = (y*w+x)*3
            ecart = max(abs(temoin[i+c]-candidat[i+c]) for c in range(3))
            if ecart:
                touches += 1
                significatifs += ecart >= 8
                centre += w*.30 < x < w*.70 and h*.25 < y < h*.75
    print(f"{chapitre}: {touches} pixels modifiés, {significatifs} >=8/255, centre {centre}.")
    assert significatifs >= 100, f"{chapitre}: aucune différence utile visible dans les rails."
    assert centre == 0, f"{chapitre}: différence indésirable dans la zone de visée."
