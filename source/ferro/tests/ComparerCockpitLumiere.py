"""A/B du matériau de cockpit Metal, même géométrie, même pose."""
from pathlib import Path
import tempfile
import sys
from ComparerVitrail import pixels

racine = Path(sys.argv[1])
with tempfile.TemporaryDirectory() as temporaire:
    for nom in ('cockpit-paysage', 'cockpit-compact'):
        def lire(cas):
            return pixels(str(racine / nom / cas / 'Pose-Unreal.png'),
                          str(Path(temporaire) / 'capture.bmp'))

        def verifier(actif, sec):
            a, b = lire(actif), lire(sec)
            w, h = a[:2]
            assert a[:2] == b[:2]
            comptes = [0, 0]
            max_delta = 0
            for y, (ca, cb) in enumerate(zip(a[2], b[2])):
                for x in range(w):
                    i = x * 3
                    delta = max(abs(ca[i+j]-cb[i+j]) for j in range(3))
                    if .17*w <= x <= .83*w:
                        assert delta == 0, (actif, x, y, delta)
                    if delta >= 8:
                        comptes[x > w/2] += 1
                        max_delta = max(max_delta, delta)
            assert min(comptes) > 80, (nom, actif, comptes)
            assert sum(comptes) < .065*w*h, (nom, actif, comptes)
            return sum(comptes), max_delta

        normal = verifier('nouveau', 'ancien')
        confort = verifier('confort', 'confort-ancien')
        print(f'{nom} : {normal[0]} pixels changés sur les ferrures, {confort[0]} en Confort ; '
              f'delta maximal {normal[1]}/{confort[1]} ; verrière centrale intacte.')
