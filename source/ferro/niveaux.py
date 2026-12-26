#!/usr/bin/env python3
"""Intègre les trois packs d'origine en tables C++ natives (150 sections)."""
import json
import math
from pathlib import Path
import struct
import sys

HERITAGE = Path(__file__).resolve().parent / "heritage"
DONNEES = HERITAGE / "niveaux"


def donnees():
    # Les enfants directs de chaque objet sont consécutifs. Une seule table de
    # chaînes pour toutes les occurrences des clés et des noms de matériaux.
    chaines = {}
    champs = []

    def indice(texte):
        if "\0" in texte:
            raise ValueError("NUL dans une chaîne")
        return chaines.setdefault(texte, len(chaines))

    def encoder(cle, valeur):
        nom = indice(cle)
        if isinstance(valeur, str):
            return nom, 1, indice(valeur)
        if isinstance(valeur, bool):
            return nom, 2, int(valeur)
        if isinstance(valeur, (int, float)) and math.isfinite(valeur):
            return nom, 0, struct.unpack("<I", struct.pack("<f", valeur))[0]
        if not isinstance(valeur, (dict, list)) or len(valeur) > 65532:
            raise ValueError(f"Champ de niveau invalide : {cle}")
        debut = len(champs)
        champs.extend([None] * len(valeur))
        elements = valeur.items() if isinstance(valeur, dict) else (("", v) for v in valeur)
        for i, (k, v) in enumerate(elements):
            champs[debut + i] = encoder(k, v)
        return nom, 3 + len(valeur), debut

    episodes = []
    for numero in (1, 2, 3):
        chemin = DONNEES / f"episode{numero}.json"
        pack = json.loads(chemin.read_text(encoding="utf-8-sig"))
        if (pack["version"] != 1 or pack["title"] != f"Ricochey Episode {numero}"
                or len(pack["levels"]) != 50):
            raise ValueError(f"Pack incompatible : {chemin}")
        episodes.append(encoder("", {"title": pack["title"], "levels": pack["levels"]}))

    def tableau(nom, elements):
        lignes = ("{%d,%d,%du}" % v for v in elements)
        return f"constexpr Champ {nom}[] = {{\n" + ",\n".join(lignes) + "\n};\n"

    if len(chaines) > 65536:
        raise ValueError("Trop de chaînes pour la table des niveaux")
    textes = ",\n".join(json.dumps(s, ensure_ascii=False) for s in chaines)
    return ('constexpr const char *textes[] = {\n' + textes + '\n};\n'
            + tableau("champs", champs) + tableau("episodes", episodes))



def main():
    if len(sys.argv) != 2:
        raise SystemExit("Usage : python3 niveaux.py DOSSIER_DE_COMPILATION")
    sortie = Path(sys.argv[1])
    sortie.mkdir(parents=True, exist_ok=True)
    regles = tuple((nom, (HERITAGE / "regles" / nom).read_text(encoding="utf-8"))
                   for nom in ("Regles.inc", "Portes.inc", "Progression.inc"))
    for nom, contenu in (("Packs.inc", donnees()), *regles):
        chemin = sortie / nom
        if not chemin.exists() or chemin.read_text(encoding="utf-8") != contenu:
            chemin.write_text(contenu, encoding="utf-8")


if __name__ == "__main__":
    main()
