"""Contrôle du cycle et de la déformation réelle, couleur neutralisée."""
import sys
import tempfile
from pathlib import Path
from ComparerMirage import pixels


def taux(a, b, ecart=28):
    assert a[:2] == b[:2], "formats d'image différents"
    n = 0
    for l, r in zip(a[2], b[2]):
        n += sum(max(abs(l[i+j] - r[i+j]) for j in (0, 1, 2)) >= ecart
                 for i in range(0, len(l), 3))
    return n / (a[0]*a[1])


def verifier_reperes(a, b):
    assert a[:2] == b[:2] == (1100, 690)
    # Pose paysage fixe. Zones opaques de la bille, de la bordure du
    # cadre et des deux montants du sas, sans prélèvement de l’arrière-plan.
    regions = {"bille": (545, 337, 559, 346), "raquette-haut": (490, 197, 638, 203),
               "raquette-gauche": (484, 214, 490, 344),
               "sas-gauche": (337, 234, 390, 470), "sas-droit": (718, 237, 765, 470)}
    for nom, (x0, y0, x1, y1) in regions.items():
        assert all(a[2][y][x0*3:x1*3] == b[2][y][x0*3:x1*3] for y in range(y0, y1)), nom
    print("Bille, raquette et deux montants du sas identiques entre avant et pic.")


if __name__ == "__main__":
    dossier = Path(sys.argv[1])
    with tempfile.TemporaryDirectory() as temporaire:
        bmp = str(Path(temporaire) / "image.bmp")
        def lire(angle, genre, phase):
            return pixels(dossier / f"{angle}-{genre}-{phase}" / "Pose-Unreal.png", bmp)
        for angle in ("paysage", "rasant"):
            assert lire(angle, "bigger", "confort-avant") == lire(angle, "bigger", "confort-pic")
            for genre in ("bigger", "slow"):
                a, b, f, v = (lire(angle, genre, p) for p in ("avant", "pic", "fin", "volume"))
                if angle == "paysage" and genre == "bigger":
                    verifier_reperes(a, b)
                assert a == f, (angle, genre, "pas de retour à la scène normale")
                geom, complet, chroma = taux(a, v), taux(a, b), taux(v, b)
                assert geom >= .035 and complet >= .075 and chroma >= .025, (angle, genre, geom, complet, chroma)
                print(f"{angle}/{genre} : volume seul {geom:.1%} ; volume et lumière {complet:.1%} ; "
                      f"lumière à géométrie constante {chroma:.1%} ; retour exact.")
