"""Comparer les PNG Metal de la serre : avant, après, Confort avant, Confort après."""
import sys
import tempfile
from pathlib import Path
from ComparerMirage import pixels


def compter(avant, apres):
    w, h = avant[:2]
    assert apres[:2] == (w, h)
    centre = lignesCentre = feuilles = reflets = 0
    for y, (a, b) in enumerate(zip(avant[2], apres[2])):
        for x in range(w):
            i = x * 3
            ecart = max(abs(a[i+j] - b[i+j]) for j in range(3))
            if .32 * w <= x < .68 * w and .23 * h <= y <= .67 * h:
                centre = max(centre, ecart)
                lignesCentre += ecart > 0
            elif ecart >= 8 and y < .85 * h:
                feuilles += 1
            elif ecart >= 8:
                reflets += 1
    assert centre <= 1 and lignesCentre <= 4 and feuilles > 1000, (centre, lignesCentre, feuilles, reflets)
    print(f"{w} × {h}: {feuilles} pixels hors trajectoire changent de ≥8/255 ; "
          f"{reflets} autres vers le sol ; axe : {lignesCentre} pixels, écart maximal {centre}/255.")


if __name__ == "__main__":
    assert len(sys.argv) == 5, __doc__
    with tempfile.TemporaryDirectory() as dossier:
        images = [pixels(p, str(Path(dossier)/"capture.bmp")) for p in sys.argv[1:]]
        compter(*images[:2])
        compter(*images[2:])
