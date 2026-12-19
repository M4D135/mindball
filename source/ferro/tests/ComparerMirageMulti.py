"""Recette native : ancien masque, nouveau, sans mirage, confort, confort sans mirage."""
import math
from pathlib import Path
import sys
import tempfile
from ComparerMirage import pixels


def echantillon(images):
    w, h = images[0][:2]
    assert all(im[:2] == (w, h) for im in images)
    avant, apres, sec, doux, doux_sec = images
    assert doux == doux_sec, "Confort doit toujours couper l'effet d’écran."
    # Ce sont les positions des deux témoins ajoutés dans le monde
    # de la recette native, identiques dans les cinq captures.
    billes = ((.141, .241), (.864, .746))
    change_avant = [0, 0]
    change_apres = [0, 0]
    peripherie = centre = 0
    for y, (a, b, temoin) in enumerate(zip(avant[2], apres[2], sec[2])):
        ry = (y + .5)/h
        for x in range(w):
            rx = (x + .5)/w
            i = x*3
            dab = max(abs(b[i+j] - temoin[i+j]) for j in range(3))
            if (rx-.5)**2+(ry-.5)**2 < .29**2:
                centre += dab > 0
            elif (rx-.5)**2+(ry-.5)**2 > .45**2:
                peripherie += dab >= 20
            for k, (cx, cy) in enumerate(billes):
                if ((rx-cx)*1.15)**2+(ry-cy)**2 < .038**2:
                    change_avant[k] += a[i:i+3] != temoin[i:i+3]
                    change_apres[k] += dab > 0
    assert not centre and not any(change_apres), (centre, change_apres)
    assert min(change_avant)>50, change_avant
    assert peripherie > w*h*.005, peripherie
    print(f"{w} × {h}: altérations autour des billes {change_avant} → {change_apres}; "
          f"{peripherie} pixels périphériques conservent une différence ≥20/255; "
          "centre intact et Confort identique sans/avec mirage.")


if __name__ == '__main__':
    assert len(sys.argv) == 6, __doc__
    with tempfile.TemporaryDirectory() as dossier:
        echantillon(tuple(pixels(path, str(Path(dossier)/"capture.bmp")) for path in sys.argv[1:]))
