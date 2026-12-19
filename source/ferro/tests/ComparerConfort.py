"""Contrôle du stimulus Metal de la recette Retour-*.png, à caméra fixe."""
from pathlib import Path
import tempfile
import sys
from ComparerVitrail import pixels

racine = Path(sys.argv[1])
with tempfile.TemporaryDirectory() as temporaire:
    for format in ('paysage', 'compact'):
        maximum, volumes = 0, []
        for i in range(2, 9):
            def lire(cas):
                fichier = racine / (format + '-' + cas) / f'Retour-{i:02d}.png'
                return pixels(str(fichier), str(Path(temporaire) / 'capture.bmp'))

            # Comparer la même phase, pas les attentes de démarrage.
            c, n = lire('confort-intense'), lire('confort-temoin')
            assert c == n, (format, i, 'Confort modifié par le stimulus visuel')
            a, b = lire('intense'), lire('temoin')
            w, h = a[:2]
            assert a[:2] == b[:2]
            forts = somme = 0
            for ca, cb in zip(a[2], b[2]):
                for x in range(w):
                    p = x * 3
                    delta = max(abs(ca[p+j]-cb[p+j]) for j in range(3))
                    forts += delta >= 48
                    somme += delta >= 8
            volumes.append(somme)
            maximum = max(maximum, forts)
        total = w*h
        assert max(volumes)>total*.035, (format, volumes, 'Le mirage intense doit rester visible')
        assert maximum<total*.22, (format, maximum, 'Écart fortement contrasté trop étendu dans la recette')
        print(f'{format} {w}×{h} : 7/7 paires Confort RGB identiques ; '
              f'effets visibles jusqu’à {max(volumes)/total:.1%} des pixels ; '
              f'écart local ≥48/255 pour au plus {maximum/total:.1%}.')
