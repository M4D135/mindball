"""Comparer les paires WARP du Voyage et de la pose fixe, sans dépendance externe."""

import csv
import sys
from pathlib import Path

from verifier_ondes import W, H, convertir

FAMILLES = ("bleue", "rouge", "dub")
INSTANTS = (0, 600, 3500, 6000, 11500, 14000)
CENTRE = (825 - 275) * (517 - 173)
BORDS = W * H - CENTRE


def mesurer(a, b):
    modifies = nets = maximum = centre = somme_centre = somme_bords = 0
    if a != b:
        for i in range(0, len(a), 3):
            r = abs(a[i] - b[i])
            g = abs(a[i + 1] - b[i + 1])
            bleu = abs(a[i + 2] - b[i + 2])
            delta = max(r, g, bleu)
            if not delta:
                continue
            modifies += 1
            maximum = max(maximum, delta)
            nets += delta >= 8
            y, x = divmod(i // 3, W)
            if 275 <= x < 825 and 173 <= y < 517:
                centre += delta >= 8
                somme_centre += r + g + bleu
            else:
                somme_bords += r + g + bleu
    moyenne = (somme_centre + somme_bords) / (3 * W * H)
    return (modifies, nets, maximum, f"{moyenne:.6f}", centre, nets - centre,
            f"{somme_centre / (3 * CENTRE):.6f}", f"{somme_bords / (3 * BORDS):.6f}")


def verifier(racine, sortie):
    lignes = (racine / "visions.log").read_text(encoding="utf-8").splitlines()
    if not (lignes and lignes[0].startswith("D3D_DRIVER_TYPE_WARP ") and
            any(s.startswith("DXGI vendeur=") for s in lignes) and lignes[-1] == "OK 51 captures WARP"):
        raise ValueError("Reçu des visions Direct3D incomplet")
    erreurs, decors = [], {}
    fond = None
    with (sortie / "visions.csv").open("w", newline="", encoding="utf-8") as rapport:
        tableau = csv.writer(rapport)
        tableau.writerow("scene,ms,vue,modifies,delta8,max,moyenne,centre8,bords8,moyenne_centre,moyenne_bords".split(","))

        def comparer(nom, ms, vue, a, b, identiques=False):
            valeurs = mesurer(a, b)
            tableau.writerow((nom, ms, vue, *valeurs))
            print(nom, ms, vue, "modifiés", valeurs[0], "delta8", valeurs[1], "max", valeurs[2])
            # Zéro pixel résiduel pour le mode Confort et les extrémités.
            if (identiques and valeurs[0]) or (not identiques and not valeurs[1]):
                erreurs.append(f"{nom}-{vue}-{ms}")

        for nom in FAMILLES:
            for ms, vue in [*((t, "Normal") for t in INSTANTS), (3500, "Confort"), (3500, "Decor")]:
                prefixe = f"Vision-{nom}-" + ("" if vue == "Normal" else vue + "-") + f"{ms:05d}-"

                def lire(suffixe):
                    return convertir(racine / (prefixe + suffixe + ".bmp"), racine)

                actif, temoin = lire("active"), lire("temoin")
                comparer(nom, ms, vue, actif, temoin, vue == "Confort" or ms in (0, 14000))
                if vue == "Decor":
                    comparer(nom, ms, "Relief", actif, lire("plat"))
                    if fond is not None and fond != temoin:
                        erreurs.append(f"{nom}-Decor-temoin")
                    fond = temoin
                    for autre, image in decors.items():
                        comparer(f"{autre}-{nom}", ms, "EntreEffets", image, actif)
                    decors[nom] = actif
    if erreurs:
        raise RuntimeError("Écarts inattendus sur les visions " + ", ".join(erreurs))


if __name__ == "__main__":
    verifier(Path(sys.argv[1]), Path(sys.argv[2]))
