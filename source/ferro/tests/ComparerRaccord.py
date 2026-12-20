"""Comparer les traces des points d'entrée QA sans dépendance externe."""
import math
import sys
from pathlib import Path


def lire(path):
    rows = []
    for line in Path(path).read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith("TRACE "):
            row = line.split()[1:]
            if len(row) != 18 or not all(math.isfinite(float(x)) for x in row):
                raise SystemExit(f"Trace invalide {path} ligne {len(rows)+1}")
            rows.append(row)
    if len(rows) != 2018:
        raise SystemExit(f"{path} : {len(rows)} pas, 2018 attendus")
    return rows


nom = "essai tick px py avance action contacts tenue arc x y X Y Z VX VY VZ ascenseurY".split()
maximum = [0.] * len(nom)
premier = None
for i, (a, b) in enumerate(zip(lire(sys.argv[1]), lire(sys.argv[2])), 1):
    for j, (u, v) in enumerate(zip(a, b)):
        ecart = abs(float(u)-float(v))
        if ecart and not premier:
            premier = f"ordre {i}, essai {a[0]}, pas {a[1]}, {nom[j]} {u} / {v}"
            print("Premier ecart numerique", premier)
        maximum[j] = max(maximum[j], ecart)
        # Même ordre, même événement, tolérance en cm (ou cm/s) pour le monde.
        seuil = 0. if j < 8 else (0.0001 if j == 17 else 0.00001)
        if ecart > seuil:
            raise SystemExit(f"Divergence ordre {i}, pas {a[1]}, {nom[j]} {u} / {v}")
print("PASS 2018 ordres", "identiques" if not premier else "dans les seuils", dict(zip(nom, maximum)))
