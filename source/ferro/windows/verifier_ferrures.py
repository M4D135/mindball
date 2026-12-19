"""A/B dans la vraie fenêtre : une seule géométrie change sous le HUD."""
from pathlib import Path
import sys
from comparer_captures import lire

for forme in ("Portrait", "Paysage"):
    d = Path(sys.argv[1])
    (w, h), avec = lire(d / f"Ferrures-{forme}-Avec.bmp")
    dim, sans = lire(d / f"Ferrures-{forme}-Sans.bmp")
    assert (w, h) == dim
    assert (w, h) == ((409, 606) if forme == "Portrait" else (1100, 690))
    gauche, droite, centre = 0, 0, 0
    for y in range(h):
        for x in range(w):
            i = (y * w + x) * 3
            if any(abs(a - b) >= 3 for a, b in zip(avec[i:i + 3], sans[i:i + 3])):
                if x < .20 * w:
                    gauche += 1
                elif x >= .80 * w:
                    droite += 1
                else:
                    centre += 1
    print(f"Ferrures {forme} {w}×{h}: {gauche} pixels à gauche, {droite} à droite, {centre} au centre.")
    assert gauche > 200 and droite > 200 and centre == 0
