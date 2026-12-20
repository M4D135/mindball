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
sources = [f for f in sorted((racine / "Surfaces").rglob("*.png"))
           if f.name.endswith(("_BC.png", "_N.png"))]
if len(sys.argv) == 4:
    # Seul le paquet C1 reçoit l'outil WIC et le chemin de son reçu.
    # Ne copier les résultats qu'une fois toutes les relectures validées.
    from tempfile import TemporaryDirectory

    outil, recu = map(Path, sys.argv[2:])
    noms = {f.name for f in sources}
    if len(sources) != 40 or len(noms) != 40:
        raise RuntimeError("40 surfaces distinctes attendues")
    with TemporaryDirectory(dir=recu.parent) as temporaire:
        bruts = Path(temporaire) / "bruts"
        prepares = Path(temporaire) / "prepares"
        bruts.mkdir()
        for fichier in sources:
            shutil.copyfile(fichier, bruts / fichier.name)
        with recu.open("wb") as journal:
            subprocess.run([outil, bruts, prepares], stdout=journal, check=True)
        if {f.name for f in prepares.iterdir()} != noms:
            raise RuntimeError("Liste des surfaces WIC incomplète")
        for nom in noms:
            with (prepares / nom).open("rb") as image:
                if image.read(24)[16:] != b"\x00\x00\x02\x00" * 2:
                    raise RuntimeError(f"Surface WIC hors 512 × 512 : {nom}")
        for nom in noms:
            shutil.copyfile(prepares / nom, textures / nom)
        print("40 surfaces WIC 512 × 512 vérifiées et copiées")
else:
    for fichier in sources:
        shutil.copyfile(fichier, textures / fichier.name)
shutil.copyfile(ferro / "ressources" / "Pont-R01.jpg", sortie / "Pont-R01.jpg")
