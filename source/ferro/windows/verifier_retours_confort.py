"""Contrôle du retour lumineux et du cadrage dans le vrai client Direct3D."""
from pathlib import Path
import sys
from comparer_captures import lire

racine = Path(sys.argv[1])
for forme, taille in (("Portrait", (409, 606)), ("Paysage", (1100, 690))):
    w, h = taille
    for etat in ("Normal", "Confort"):
        nom = f"Retour-Lumiere-{forme}-{etat}"
        def lire_pose(pose):
            dim, image = lire(racine / f"{nom}-{pose}.bmp")
            assert dim == taille, (nom, pose, dim)
            return image

        calme = lire_pose("Repos")
        pousse = lire_pose("Poussee")
        images = [lire_pose(f"Phase-{i}") for i in range(2, 6)]
        if etat == "Confort":
            assert calme == pousse and all(a == calme for a in images), nom
            print(f"{nom} : 5 comparaisons RGB identiques sur {w}×{h}.")
            continue
        assert pousse != calme, nom
        # Le zoom Normal est volontaire. Le profil de lumière est comparé
        # au témoin avec le même zoom, pas à l'image avant la poussée.
        volumes, forts = [], []
        for image in images:
            delta = [abs(a - b) for a, b in zip(image, pousse)]
            maxi = [max(delta[i:i+3]) for i in range(0, len(delta), 3)]
            volumes.append(sum(v >= 8 for v in maxi))
            forts.append(sum(v >= 48 for v in maxi))
        assert max(volumes) >= 300 and max(forts) < w*h*.22, (nom, volumes, forts)
        print(f"{nom} : effet réel {max(volumes)} pixels >=8/255 ; "
              f"forts {max(forts)}/{w*h} à >=48/255 avec zoom égal.")
