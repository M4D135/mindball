"""Consommation du vrai premier WallBounce à phase visuelle déterministe."""
import tempfile
from pathlib import Path
import sys
from ComparerMirage import pixels


def fortes(a, b):
    w, h, lignes = a
    assert (w, h) == b[:2]
    points = []
    for y, (l, r) in enumerate(zip(lignes, b[2])):
        if l == r:
            continue
        for i in range(0, len(l), 3):
            if max(abs(l[i+j]-r[i+j]) for j in (0, 1, 2)) >= 24:
                points.append((i//3, y))
    return points


def ecart_arrondi(a, b):
    # La spécialisation avec/sans amorce peut arrondir un canal différemment
    # à la quantification Metal, même là où l'amorce vaut exactement zéro.
    assert a[:2] == b[:2]
    return max((abs(x-y) for l,r in zip(a[2],b[2]) if l!=r
                for x,y in zip(l,r) if x!=y), default=0)


if __name__ == "__main__":
    d = Path(sys.argv[1])
    with tempfile.TemporaryDirectory() as temporaire:
        bmp = str(Path(temporaire) / "image.bmp")
        def lire(mode, phase):
            return pixels(d / mode / f"Front-{phase:02}.png", bmp)
        for age in (0, 1, 2):
            actif, base = lire("actif", age), lire("temoin", age)
            w, h = actif[:2]
            points = fortes(actif, base)
            assert all(x > .70*w for x, _ in points), (age, "effet au-delà du mur frappé")
            assert len(points)<.008*w*h, (age, len(points))
            if age==0:
                assert len(points)>20, "pas d'éclat sur l'image du choc"
            print(f"Image +{age} : {len(points)} pixels nettement modifiés sur la paroi droite.")
        for age in (7, 13, 72):
            assert ecart_arrondi(lire("actif", age), lire("temoin", age))<=1, (age, "rémanence")
        for age in (0, 1, 2, 7):
            assert lire("confort-actif", age) == lire("confort-sec", age), (age, "Confort")
            assert ecart_arrondi(lire("sas-actif", age), lire("sas-sec", age))<=1, (age, "Vrai sas")
        print("Le rail global, les anneaux tardifs, Confort et le vrai sas ne changent pas.")
