"""Contrôle pixel à pixel de la projection recette Metal à pose égale."""
from pathlib import Path
import tempfile
import sys
from ComparerVitrail import pixels

racine = Path(sys.argv[1])
with tempfile.TemporaryDirectory() as temporaire:
    for taille in ('paysage', 'compact'):
        def lire(nom):
            return pixels(str(racine / taille / nom / 'Pose-Unreal.png'),
                          str(Path(temporaire) / 'capture.bmp'))

        assert lire('confort') == lire('confort-sec')
        def comparer(actif, sec):
            a, b = lire(actif), lire(sec)
            w, h = a[:2]
            assert a[:2] == b[:2]
            touches = set()
            for y, (ca, cb) in enumerate(zip(a[2], b[2])):
                for x in range(w):
                    i = x * 3
                    delta = max(abs(ca[i+j]-cb[i+j]) for j in range(3))
                    if y <= h*.68 or y >= h*.84:
                        assert delta == 0, (actif, x, y, delta)
                    if delta >= 10:
                        touches.add((x,y))
            assert len(touches) >= 70, (actif, len(touches))
            return touches

        depart = comparer('slow', 'sec')
        fin = comparer('slow-fin', 'sec')
        effacement = comparer('pierce', 'pierce-sec')
        assert len(depart & fin) < .40 * min(len(depart),len(fin))
        print(f'{taille} : {len(depart)}/{len(fin)} px poursuite initiale/finale, '
              f'{len(effacement)} px effacement. Haut/mire et Confort inchangés.')
