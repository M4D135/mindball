"""Contrôler la série WARP du rythme, conserver les PNG et les écarts RGB."""

import csv
import re
import sys
from pathlib import Path

from verifier_ondes import convertir
from verifier_visions import mesurer

PAIRES = (("Normal", "avant", "apres"), ("Confort", "neutre", "confort"))


def verifier(racine, sortie):
    lignes = (racine / "rythme.log").read_text(encoding="utf-8").splitlines()
    if not (lignes and lignes[0].startswith("D3D_DRIVER_TYPE_WARP hors ecran 1100x690 ")
            and any(s.startswith("DXGI vendeur=") for s in lignes)):
        raise ValueError("Reçu Direct3D WARP manquant")
    prises = {}
    for ligne in lignes:
        if not ligne.startswith("Rythme-"):
            continue
        fichier, *parametres = ligne.split()
        if not re.fullmatch(r"Rythme-[0-9]{2}-(avant|apres|neutre|confort)\.bmp", fichier) or fichier in prises:
            raise ValueError(f"Nom de capture inattendu ou répété {fichier}")
        etat = dict(p.split("=", 1) for p in parametres)
        prises[fichier] = tuple(etat[k] for k in ("section", "tick", "distance", "oeil", "projection"))
    n, reste = divmod(len(prises), 4)
    if not n or reste or lignes[-1] != f"OK {len(prises)} captures WARP":
        raise ValueError("Série de captures incomplète")
    attendues = {f"Rythme-{i:02d}-{nom}.bmp" for i in range(n)
                 for _, a, b in PAIRES for nom in (a, b)}
    if set(prises) != attendues or {f.name for f in racine.glob("Rythme-*.bmp")} != attendues:
        raise ValueError("Les fichiers et le journal doivent couvrir les mêmes paires successives")

    erreurs = []
    visibles = 0
    with (sortie / "rythme.csv").open("w", newline="", encoding="utf-8") as rapport:
        tableau = csv.writer(rapport)
        tableau.writerow("echantillon,vue,modifies,delta8,max,moyenne,centre8,bords8,moyenne_centre,moyenne_bords".split(","))
        for i in range(n):
            for vue, a, b in PAIRES:
                premier, second = (f"Rythme-{i:02d}-{nom}.bmp" for nom in (a, b))
                if prises[premier] != prises[second]:
                    erreurs.append(f"{i:02d} {vue}, cadrage ou pas différent")
                valeurs = mesurer(convertir(racine / premier, racine), convertir(racine / second, racine))
                tableau.writerow((f"{i:02d}", vue, *valeurs))
                print(f"{i:02d}", vue, "modifiés", valeurs[0], "delta8", valeurs[1], "max", valeurs[2])
                if vue == "Confort" and valeurs[0]:
                    erreurs.append(f"{i:02d} signal résiduel en Confort")
                if vue == "Normal" and valeurs[1]:
                    visibles += 1
    # Une pulsation peut être nulle à certains instants du morceau.
    if not visibles:
        erreurs.append("aucune variation à delta RGB ≥ 8 dans toute la série")
    if erreurs:
        raise RuntimeError(", ".join(erreurs))
    print(f"OK {n} échantillons, {visibles} avec variation à delta RGB ≥ 8, zéro pixel modifié en Confort")


if __name__ == "__main__":
    verifier(Path(sys.argv[1]), Path(sys.argv[2]))
