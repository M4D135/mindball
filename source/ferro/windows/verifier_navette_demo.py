"""Isoler la vraie navette dans trois plans : même scène, même caméra, même phase."""
from pathlib import Path
import sys
from comparer_captures import lire

d = Path(sys.argv[1])
for k, plan in enumerate(("poursuite", "latéral", "poste fixe"), 1):
    taille, acteur = lire(d / f"Navette-R01-QA-{k}-Actif.bmp")
    t, vide = lire(d / f"Navette-R01-QA-{k}-Temoin.bmp")
    assert taille == t == (1100, 690), (plan, taille, t)
    delta = [i for i in range(0, len(acteur), 3)
             if max(abs(x - y) for x, y in zip(acteur[i:i+3], vide[i:i+3])) >= 12]
    assert len(delta) >= 500, (plan, len(delta))
    x = [(i // 3) % taille[0] for i in delta]
    y = [(i // 3) // taille[0] for i in delta]
    assert max(x) - min(x) >= 35 and max(y) - min(y) >= 20, (plan, len(delta))
    print(plan, len(delta), "pixels attribuables à la R-01 sur la même vue")
