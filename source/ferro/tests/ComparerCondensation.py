"""Comparer les PNG Metal de la serre : avant, après, Confort avant, Confort après."""
import sys
import tempfile
from pathlib import Path
from ComparerMirage import pixels


def contours(avant, apres):
    w, h = avant[:2]
    assert apres[:2] == (w, h)
    centre = peripherie = fort = luminosite = 0
    for y, (a, b) in enumerate(zip(avant[2], apres[2])):
        for x in range(w):
            i = x * 3
            ecart = max(abs(a[i+j] - b[i+j]) for j in range(3))
            if .32 * w <= x < .68 * w:
                centre += ecart > 0
            elif ecart:
                peripherie += 1
                fort += ecart >= 8
                luminosite += max(b[i+j] - a[i+j] for j in range(3)) >= 8
    return centre, peripherie, fort, luminosite


def verifier(avant, apres, doux_avant, doux_apres):
    n = contours(avant, apres)
    doux = contours(doux_avant, doux_apres)
    assert n[0] == doux[0] == 0, (n, doux)
    assert n[1] > 300 and n[2] > 40 and n[3] > 20, n
    assert 0 < doux[2] < n[2], (n, doux)
    print(f"{avant[0]} × {avant[1]} : {n[1]} pixels latéraux modifiés, {n[2]} ≥ 8/255 ; "
          f"{doux[2]} en Confort, aucun pixel affecté dans l’axe central.")


if __name__ == "__main__":
    assert len(sys.argv) == 5, __doc__
    with tempfile.TemporaryDirectory() as dossier:
        verifier(*(pixels(p, str(Path(dossier)/"capture.bmp")) for p in sys.argv[1:]))
