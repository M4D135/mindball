"""Importer les maillages et les atlas du banc de la chambre II, une seule fois.

Le jeu et ses compilations utilisent directement les données exportées. L'atelier
seul a besoin du modèle Blender et de son archive Ferro d'origine.
"""
import argparse
import hashlib
from pathlib import Path
from zipfile import ZipFile

PLANS = Path(__file__).resolve().parents[3] / "ressources/Plans"
ARCHIVE = "be57fc9d27b7097b75eafd72ea38106a7f2811c63fb2774b3de2e2d2588d20d2"
MODELE = "728770c700e319930a1c90ac1c36c337e649dcf8a19e9fc84be047e2d4fd1aac"


def verifier(fichier, empreinte):
    with fichier.open("rb") as f:
        if hashlib.file_digest(f, "sha256").hexdigest() != empreinte:
            raise ValueError(f"Source inattendue : {fichier}")


def importer(archive):
    verifier(archive, ARCHIVE)
    PLANS.mkdir(exist_ok=True)
    noms = ["Cameras.bin", "Details.png", "Distance.mm16", "Sourcils.png"]
    for lot in ("Fond", "Proche"):
        noms += [lot + ext for ext in (".sommets", ".classes", "-eclaire.png", "-relief.png")]
    with ZipFile(archive) as z:
        for nom in noms:
            (PLANS / nom).write_bytes(z.read("Trip-Chambre-II/" + nom))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive", type=Path)
    importer(p.parse_args().archive)
