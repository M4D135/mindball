"""Six passes alternées. WARP chronomètre l'ouverture avant la première image."""
from collections import defaultdict
from pathlib import Path
from statistics import median
import sys

from CadenceVirages import bilan


def lire(fichier, mode):
    bilan(fichier)
    lignes = fichier.read_text(encoding="utf-8", errors="replace").splitlines()
    images = [l.split() for l in lignes if l.startswith("CADENCE ")]
    ms = [float(l[4]) for l in images]
    profil = [l.split() for l in lignes if l.startswith("PROFIL ")]

    def champ(nom, indice):
        return float(next(l for l in profil if l[1] == nom)[indice])

    if champ("cache", 2) != int(mode == "apres"):
        raise ValueError("Mauvais réglage du cache")
    warp = images[0][1] == "WARP"
    ouverture = champ("ouverture", 2) if warp else 0.
    resultat = dict(preparation=champ("cache", 4), shaders=champ("WARP" if warp else "Metal", 3),
                    ressources=champ("WARP" if warp else "Metal", 5), maillage=champ("maillage", 2),
                    entree_jeu=champ("entree", 3), entree_temoin=champ("entree", 5),
                    reprise_jeu=champ("reprise", 3), reprise_temoin=champ("reprise", 5),
                    pas_max=max(float(l[4]) for l in profil if l[1] == "pas"),
                    ouverture=ouverture, image1=ms[0], entree=ouverture+ms[0], reprise=ms[261],
                    maximum=max(ms), hors_budget=sum(v > 1000/60 for v in ms))
    if not warp:
        resultat["pretextures"] = champ("pretextures", 2) if mode == "apres" else 0.
        resultat["textures"] = champ("textures", 3)
        resultat["gpu1"] = float(images[0][5])
        resultat["gpu262"] = float(images[261][5])
    return resultat


for chemin in sys.argv[1:]:
    valeurs = defaultdict(list)
    for i in range(1, 4):
        for mode in ("avant", "apres"):
            for nom, v in lire(Path(chemin) / f"{mode}{i}.log", mode).items():
                valeurs[nom].append(v)
    print("Mesure, A1 B1 A2 B2 A3 B3, médianes A B")
    for nom, v in valeurs.items():
        print(nom, *(round(x, 4) for x in v), "=>", round(median(v[::2]), 4), round(median(v[1::2]), 4))
