"""Reprend les mêmes maillages et PNG de surface que le paquet Mac."""
import shutil
import subprocess
import sys
from pathlib import Path

ferro = Path(__file__).resolve().parent.parent
racine = ferro / "heritage" / "ressources"
sortie = Path(sys.argv[1])
subprocess.run([sys.executable, ferro / "moteur" / "maillages.py",
                racine / "Maillages", sortie / "Maillages"], check=True)
subprocess.run([sys.executable, ferro / "moteur" / "environnement.py",
                sortie / "Neons.rgba16f"], check=True)
textures = sortie / "Surfaces"
textures.mkdir(parents=True, exist_ok=True)
for fichier in sorted((racine / "Surfaces").rglob("*.png")):
    if fichier.name.endswith(("_BC.png", "_N.png")):
        shutil.copyfile(fichier, textures / fichier.name)
shutil.copyfile(ferro / "ressources" / "Pont-R01.jpg", sortie / "Pont-R01.jpg")
