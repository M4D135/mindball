"""Reflets Direct3D : même maillage, même vraie fenêtre, deux matériaux."""
from pathlib import Path
import sys
from comparer_captures import lire

racine = Path(sys.argv[1])
for forme, taille in (("Portrait", (409, 606)), ("Paysage", (1100, 690))):
    for mode in ("Normal", "Confort"):
        nom = f"Ferrures-Lumiere-{forme}-{mode}"
        dim, actif = lire(racine / f"{nom}-Actif.bmp")
        dim_b, temoin = lire(racine / f"{nom}-Temoin.bmp")
        assert dim == dim_b == taille
        w, h = dim
        comptes = [0, 0]
        delta_max = 0
        for y in range(h):
            for x in range(w):
                i = (y * w + x) * 3
                delta = max(abs(a - b) for a, b in zip(actif[i:i+3], temoin[i:i+3]))
                if .20*w <= x < .80*w:
                    assert delta == 0, (nom, x, y, delta)
                if delta >= 8:
                    comptes[x >= w // 2] += 1
                    delta_max = max(delta_max, delta)
        assert min(comptes) > 80, (nom, comptes)
        assert sum(comptes) < .065*w*h, (nom, comptes)
        print(f"{nom} : {comptes[0]} gauche + {comptes[1]} droite (delta >= 8), maximum {delta_max}/255, centre identique.")
