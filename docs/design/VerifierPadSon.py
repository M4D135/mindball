"""Rapprocher les émissions PCM des contacts physiques de la trace de référence."""
import math
import sys
from collections import Counter
from pathlib import Path


def verifier(rep):
    sons = []
    attendus = []
    lignes = (rep / "pad.log").read_text(encoding="utf-8", errors="replace").splitlines()
    muet = (rep / "muet.log").read_text(encoding="utf-8", errors="replace").splitlines()
    if not any(s.startswith("PASS pad Y") for s in lignes) or not any(s.startswith("PASS pad Confort") for s in muet):
        raise ValueError("Cycle incomplet")
    if any(s.startswith("PCM ") for s in muet):
        raise ValueError("Signal en mode muet")
    if [s for s in lignes if s.startswith("TRACE ")] != [s for s in muet if s.startswith("TRACE ")]:
        raise ValueError("Trajectoire modifiée en mode muet")
    pas = 0
    noms = {1: "service", 2: "impact", 8: "prise", 16: "perte"}
    for ligne in lignes:
        if ligne.startswith("PCM "):
            _, nom, tick, niveau = ligne.split()
            if not math.isfinite(float(niveau)) or float(niveau) <= 0:
                raise ValueError(ligne)
            sons.append((pas+1, int(tick), nom))
        if ligne.startswith("TRACE "):
            pas += 1
            champs = ligne.split()
            tick, masque = int(champs[2]), int(champs[7])
            if masque:
                attendus.append((pas, tick, noms[masque]))
            if champs[1] == "1" and tick == 1497:
                attendus.append((pas, tick, "arrivee"))
    if pas != 2018 or sons != attendus or len(sons) != 27:
        raise ValueError(f"Décalage PCM dans {rep}")
    print(rep, pas, "pas", dict(Counter(v[2] for v in sons)), "silence vérifié")
    return sons


reference = verifier(Path(sys.argv[1]))
for dossier in sys.argv[2:]:
    if verifier(Path(dossier)) != reference:
        raise ValueError("Événements différents entre plateformes")
