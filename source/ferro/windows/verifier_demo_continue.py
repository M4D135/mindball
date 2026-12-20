"""Vérifier les captures D3D du pilote et les témoins du même pas."""

import csv
import re
import sys
from pathlib import Path

from verifier_ondes import convertir
from verifier_visions import mesurer

TEMOINS = {0: "turbo", 3: "navette", 5: "onde", 6: "onde", 7: "onde",
           8: "navette", 11: "navette", 16: "capsule"}


def verifier(racine, sortie):
    lignes = (racine / "demo.log").read_text(encoding="utf-8").splitlines()
    if not (len(lignes) >= 4 and lignes[0].startswith("D3D_DRIVER_TYPE_WARP hors ecran 1100x690 ")
            and lignes[1].startswith("DXGI vendeur=") and " nom=" in lignes[1]
            and re.fullmatch(r"FIN tick=21600 prises=\d+ retourTitre=1", lignes[-2])
            and lignes[-1] == "OK 20 captures WARP 8 temoins"):
        raise ValueError("Reçu WARP incomplet ou retour au titre absent")
    photos, temoins = {}, {}
    for l in lignes[2:-2]:
        fichier, *champs = l.split()
        m = re.fullmatch(r"(Temoin-)?Demo-([0-9]{2})-[a-z0-9-]+\.bmp", fichier)
        if not m:
            raise ValueError(f"Nom de capture inattendu {fichier}")
        table = temoins if m[1] else photos
        index = int(m[2])
        if index in table:
            raise ValueError(f"Capture en double {fichier}")
        table[index] = fichier, dict(x.split("=", 1) for x in champs)
    if set(photos) != set(range(20)) or temoins.keys() != TEMOINS.keys():
        raise ValueError("Repères ou témoins manquants")
    noms = {f for f, _ in [*photos.values(), *temoins.values()]}
    if {f.name for f in racine.glob("*Demo-*.bmp")} != noms:
        raise ValueError("Fichiers et journal incohérents")
    erreurs, sols, plans = [], set(), set()
    tick, ramassages, ondes = 0, 0, 0
    with (sortie / "demo.csv").open("w", newline="", encoding="utf-8") as rapport:
        tableau = csv.writer(rapport)
        tableau.writerow(["image", *photos[0][1], "test", "modifies", "delta8", "max", "moyenne",
                          "centre8", "bords8", "moyenne_centre", "moyenne_bords"])
        for i in range(20):
            nom, etat = photos[i]
            plan, sol = int(etat["plan"]), int(etat["sol"])
            plans.add(plan)
            sols.add(sol)
            if (int(etat["tick"]) <= tick or int(etat["prises"]) < ramassages
                    or sol not in (0, 1, 2) or int(etat["pixels"]) <= 500):
                erreurs.append(f"État incohérent {nom}")
            tick, ramassages = int(etat["tick"]), int(etat["prises"])
            if int(etat["navette"]) != (7 if plan else 0) or (plan and float(etat["marge"]) <= 30):
                erreurs.append(f"Navette hors cadre ou répétée {nom}")
            if i in (15, 18) and etat["collecte"] != "1":
                erreurs.append(f"Aucun ramassage à la prise {nom}")
            if i == 0 and (etat["turbo"] != "1" or etat["commande"] != "1"):
                erreurs.append("Turbo absent ou commande fictive")
            rgb = convertir(racine / nom, racine)
            valeurs = [""] * 8
            if i in temoins:
                temoin, controle = temoins[i]
                test = TEMOINS[i]
                if (controle["origine"] != nom or controle["tick"] != etat["tick"]
                        or controle["test"] != test or temoin != f"Temoin-{nom[:-4]}-{test}.bmp"):
                    raise ValueError(f"Témoin mal associé {temoin}")
                valeurs = mesurer(rgb, convertir(racine / temoin, racine))
                if test == "onde":
                    ondes += int(valeurs[1] > 0)
                elif not valeurs[1]:
                    erreurs.append(f"Effet absent du rendu {test} {nom}")
                print(nom, test, "modifiés", valeurs[0], "delta8", valeurs[1], "max", valeurs[2])
            tableau.writerow([nom, *(etat[k] for k in photos[0][1]), TEMOINS.get(i, ""), *valeurs])
    if plans != {0, 1, 2, 3}:
        erreurs.append(f"Vues incomplètes {plans}")
    if not ondes:
        erreurs.append("Aucun front d’onde visible dans les trois prises")
    if erreurs:
        raise RuntimeError(", ".join(erreurs))
    print("OK 20 vues, 8 témoins, 21 600 pas, retour au titre, motifs", sorted(sols),
          "ondes visibles à delta RGB >= 8", ondes, "/ 3")


if __name__ == "__main__":
    verifier(Path(sys.argv[1]), Path(sys.argv[2]))
