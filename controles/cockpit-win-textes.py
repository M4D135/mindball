#!/usr/bin/env python3
"""Inventaire des textes de l'accueil et du tableau de bord Windows : chaque
chaîne L"…" de l'original doit se lire telle quelle dans le portage, et le
portage n'en ajoute aucune. Le banc compare ensuite les textes dessinés ; cet
inventaire couvre aussi les langues qu'un tirage n'aurait pas montrées.
"""
import os
import re
import sys
from pathlib import Path

racine = Path(__file__).resolve().parent.parent
origine = Path(os.environ["C1_WIN_TEMOIN"]) / "source/ferro/windows"
rust = racine / "ricochey-natif/src/menu_win"
# Présents dans l'original hors des drapeaux de C1.
HORS_C1 = {"FERRO   /   R-01"}
# Seule chaîne étroite : le message de l'exception du tableau de bord.
ETROITES = {"Tampon cockpit Windows indisponible"}
# Assemblés autrement en Rust, par format! : le banc compare le résultat.
ASSEMBLES = {
    "cockpit": {" VIES": "{} VIES", " / ": "{} / {}", "   ": "{modules}   {} / {}",
                "   ·   SECTEUR ": "{mode}   ·   SECTEUR {}", " s   ·   ÉCHAP : QUITTER": "{} s   ·   ÉCHAP : QUITTER",
                "SCORE ": "SCORE {}   ·   COMBO {}", "   ·   COMBO ": "SCORE {}   ·   COMBO {}", "SCORE   ": "SCORE   {}"},
    "accueil": {" / 160": "{sas} / 160"},
}


def chaines(texte, motif):
    return {bytes(m, "utf-8").decode("unicode_escape").encode("latin-1").decode("utf-8") if "\\" in m else m
            for m in re.findall(motif, texte)}


echec = False
for module, fichier in (("cockpit", "Cockpit.hpp"), ("accueil", "Accueil.hpp")):
    c = (origine / fichier).read_text(encoding="utf-8")
    c = re.sub(r"//[^\n]*", "", c)
    r = (rust / f"{module}.rs").read_text(encoding="utf-8")
    r = r.split("#[cfg(test)]")[0]
    r = re.sub(r"^\s*//[^\n]*\n", "", r, flags=re.M)
    attendues = chaines(c, r'L"((?:[^"\\]|\\.)*)"') - HORS_C1 - {""}
    presentes = chaines(r, r'"((?:[^"\\]|\\.)*)"') - {""}
    attendues |= {t for t in ETROITES if f'"{t}"' in c}
    formats = ASSEMBLES[module]
    for t in sorted(attendues):
        if t not in presentes and formats.get(t) not in presentes:
            print(f"{fichier} : « {t} » absent de {module}.rs")
            echec = True
    for t in sorted(presentes - attendues - set(formats.values())):
        print(f"{module}.rs : « {t} » absent de {fichier}")
        echec = True
    print(f"{fichier} : {len(attendues)} textes retrouvés dans {module}.rs")
sys.exit(echec)
