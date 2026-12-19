"""Vérifie deux paires WARP sans extrapoler une performance matérielle."""
import sys
from pathlib import Path
from comparer_captures import lire

racine = Path(sys.argv[1])
for chapitre in ("Observatoire", "Vortex"):
    (w, h), temoin = lire(racine / f"{chapitre}-temoin.bmp")
    taille, candidat = lire(racine / f"{chapitre}-candidat.bmp")
    assert (w, h) == taille == (1100, 690)
    significatifs = centre = cadrage = crête = touches = 0
    for y in range(h):
        for x in range(w):
            i = (y*w+x)*3
            ecart = max(abs(temoin[i+c]-candidat[i+c]) for c in range(3))
            if ecart:
                touches += 1
                significatifs += ecart >= 8
                # L'axe de la boule doit rester identique. Un cadre de
                # garde plus large continue de signaler la diffusion au bord.
                centre += w*.33 < x < w*.67 and h*.25 < y < h*.75
                if w*.30 < x < w*.70 and h*.25 < y < h*.75:
                    cadrage += 1
                    crête = max(crête, ecart)
    print(f"{chapitre}: {touches} pixels modifiés, {significatifs} >=8/255, axe {centre}, cadre large {cadrage}, maximum cadre {crête}/255.")
    assert significatifs >= 100, f"{chapitre}: aucune différence utile visible dans les rails."
    assert centre == 0, f"{chapitre}: différence indésirable dans l'axe de visée."
    assert cadrage <= 8 and crête <= 1, f"{chapitre}: diffusion excessive au bord du cadre de garde."
