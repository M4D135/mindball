"""Rejoue le contrôle PNG de deux signatures optiques réellement collectées."""
import math
from pathlib import Path
import tempfile
import sys

from ComparerMirage import pixels, comparer


def aberrations(a, b):
    largeur, hauteur, lignes = a
    assert (largeur, hauteur) == b[:2]
    forts = total = 0
    for y, (l, r) in enumerate(zip(lignes, b[2])):
        ry = (y + .5) / hauteur - .5
        for x in range(largeur):
            rayon = math.hypot(((x + .5) / largeur - .5) * 1.05, ry)
            if rayon < .44:
                continue
            total += 1
            forts += max(abs(l[x*3+j] - r[x*3+j]) for j in range(3)) >= 40
    return forts / total


if __name__ == "__main__":
    dossier = Path(sys.argv[1])
    pics = {}
    with tempfile.TemporaryDirectory() as temporaire:
        courant = str(Path(temporaire) / "image.bmp")
        for famille in ("bigger", "slow"):
            images = {phase: pixels(dossier / f"{famille}-{phase}" / "Pose-Unreal.png", courant)
                      for phase in ("avant", "pic", "fin", "confort-sec", "confort-actif")}
            assert images["avant"] == images["fin"], (famille, "la vision ne s'efface pas")
            assert images["confort-sec"] == images["confort-actif"], (famille, "Confort modifié")
            consulter = aberrations(images["pic"], images["avant"])
            assert consulter >= .14, (famille, consulter)
            print(f"{famille} : avant = après et Confort inchangé ; bordure forte : {consulter:.1%}")
            comparer(images["pic"], images["avant"])
            pics[famille] = images
        # Bigger agrandit la vraie raquette, Slow change la vitesse : les
        # témoins ne sont pas la même partie. Comparer les DELTAS de rendu.
        def delta(f):
            a, b = pics[f]["pic"], pics[f]["avant"]
            return a[:2] + (tuple(bytes(max(0,min(255,128+x-y)) for x,y in zip(l,r))
                                  for l,r in zip(a[2],b[2])),)
        distinction = aberrations(delta("bigger"), delta("slow"))
        assert distinction >= .14, distinction
        print(f"Signatures distinctes : {distinction:.1%} de leurs pixels périphériques diffèrent d'au moins 40/255.")
