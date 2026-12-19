"""Contrôle d'un dossier de poses natives Vortex avec/sans chaque famille."""
from pathlib import Path
import sys
import tempfile
import subprocess
import struct

def pixels(path, travail):
    subprocess.run(["sips", "-s", "format", "bmp", path, "--out", travail],
                   check=True, stdout=subprocess.DEVNULL)
    contenu = Path(travail).read_bytes()
    debut = struct.unpack_from("<I", contenu, 10)[0]
    largeur, hauteur, plans, bits, compression = struct.unpack_from("<iiHHI", contenu, 18)
    assert contenu[:2] == b"BM" and plans == 1 and bits == 24 and not compression
    pas = (largeur * 3 + 3) & ~3
    return largeur, abs(hauteur), tuple(
        contenu[debut + i * pas:debut + i * pas + largeur * 3]
        for i in (range(abs(hauteur)) if hauteur < 0 else range(hauteur - 1, -1, -1))
    )


def corriger(dossier):
    dossier = Path(dossier)
    with tempfile.TemporaryDirectory() as temporaire:
        def analyse(nom):
            return pixels(str(dossier / nom / 'Pose-Unreal.png'),
                          str(Path(temporaire) / 'capture.bmp'))

        a = analyse('shield')
        p = analyse('pierce')
        old_a = analyse('shield-sec')
        old_p = analyse('pierce-sec')
        assert analyse('confort-shield') == analyse('confort-shield-sec')
        w, h = a[:2]
        assert all(im[:2] == (w, h) for im in (p, old_a, old_p))
        oeil, pyramide = set(), set()
        for y, (ca, cp, wa, wp) in enumerate(zip(a[2], p[2], old_a[2], old_p[2])):
            for x in range(w):
                i = x * 3
                delta_a = max(abs(ca[i+j]-wa[i+j]) for j in range(3))
                delta_p = max(abs(cp[i+j]-wp[i+j]) for j in range(3))
                if .40*w < x < .60*w and .32*h < y < .57*h:
                    # La bille et le trait de mire ne dépendent pas de
                    # l'animation d'une fresque latérale.
                    assert delta_a == delta_p == 0, (x, y, delta_a, delta_p)
                if delta_a >= 12:
                    oeil.add((x,y))
                if delta_p >= 12:
                    pyramide.add((x,y))
        assert min(len(oeil),len(pyramide))>100, (len(oeil),len(pyramide))
        assert len(oeil & pyramide)<.35*min(len(oeil),len(pyramide))
        print(f'{w} × {h} : œil ({len(oeil)} px), pyramide ({len(pyramide)} px), '
              f'recouvrement {len(oeil & pyramide)} px ; mire intacte ; Confort sans réaction au bit près.')


if __name__ == '__main__':
    corriger(sys.argv[1])
