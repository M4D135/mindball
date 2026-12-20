"""Assembler uniquement le candidat local MSVC, en conservant les ressources de référence."""
import hashlib
import json
import shutil
import sys
from pathlib import Path

ici = Path(__file__).resolve().parent
base = Path(sys.argv[1])
kit = Path(sys.argv[2])
liste = json.loads((ici / "candidat.json").read_text(encoding="utf-8"))
sortie = kit / "candidat local"
sortie.mkdir(parents=True)
for item in liste:
    nom = item["fichier"]
    sha = hashlib.sha256((base / nom).read_bytes()).hexdigest()
    if nom == "Ricochey.exe":
        if sha == item["sha256"]:
            raise ValueError("Ancien exécutable WARP")
        item["sha256"] = sha
        item["dxgi"] = True
        item["texture"] = True
        item["sondeClassique"] = True
    elif sha != item["sha256"]:
        raise ValueError(f"Ressource modifiée {nom}")
    (sortie / nom).parent.mkdir(exist_ok=True, parents=True)
    shutil.copyfile(base / nom, sortie / nom)
(kit / "candidat.json").write_text(json.dumps(liste, indent=2), encoding="utf-8")
shutil.copyfile(ici / "Verifier-Ricochey.ps1", kit / "Verifier-Ricochey.ps1")
for nom in ("RECETTE-PC-VIRAGES.md", "ESSAI-MANUEL.md"):
    shutil.copyfile(ici.parents[1] / "docs/design" / nom, kit / ("LIRE-MOI.md" if nom.startswith("RECETTE") else nom))
