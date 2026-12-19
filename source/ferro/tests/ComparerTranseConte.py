"""Contrôle du cycle du Conte sans traitement écran."""
import sys
import tempfile
from pathlib import Path
from ComparerMirage import pixels
from ComparerTranseVolume import taux


if __name__ == "__main__":
    dossier = Path(sys.argv[1])
    with tempfile.TemporaryDirectory() as temporaire:
        bmp = str(Path(temporaire) / "image.bmp")
        def lire(angle, phase):
            return pixels(dossier / f"{angle}-{phase}" / "Pose-Unreal.png", bmp)
        for angle in ("paysage", "rasant"):
            a, b, f, c0, c1 = (lire(angle, p) for p in
                               ("avant", "pic", "fin", "confort-sec", "confort-actif"))
            assert a == f and c0 == c1, angle
            variation = taux(a, b)
            assert variation >= .18, (angle, variation)
            w, h = a[:2]
            # Bille centrale : on ne tolère pas d’habiller le premier plan.
            # Le même carré de 5×5 est à l'intérieur de la bille pour les
            # deux poses, même quand les reliures autour de la porte changent.
            x, y = w//2, h//2
            assert all(a[2][j][(x-2)*3:(x+3)*3] == b[2][j][(x-2)*3:(x+3)*3]
                       for j in range(y-2, y+3)), angle
            print(f"{angle} : variation {variation:.1%} ; centre de la bille, Confort et retour exacts.")
