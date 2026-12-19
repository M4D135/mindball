"""Contrôle le rendu Metal en mouvement, à partir des lignes FONDU de l'essai QA."""
from pathlib import Path
import sys


def verifier(chemin):
    images = [tuple(map(float, ligne.split()[1:]))
              for ligne in chemin.read_text().splitlines() if ligne.startswith("FONDU ")]
    assert images, f"{chemin}: aucune mesure du rendu"
    assert all(a[0] + 1 == b[0] for a, b in zip(images, images[1:])), f"{chemin}: image manquante"
    avant = [v for v in images if v[1] <= v[3] - 150 and v[5] >= 0]
    proches = [v for v in images if v[1] >= v[3] and v[2] < v[4] - 2.01 and v[5] >= 0]
    defaut_corrige = [v for v in proches if v[1] > v[4] + 150]
    disparues = [v for v in images if v[5] < 0]
    assert avant and proches and defaut_corrige and disparues, f"{chemin}: traversée incomplète"
    assert all(v[5] == 1 for v in avant), f"{chemin}: début trop loin"
    assert all(abs(v[5] - .48) < 1e-5 for v in proches), f"{chemin}: retour à l'opaque avant la caméra"
    assert all(v[2] >= v[4] - 2.01 for v in disparues), f"{chemin}: obstacle enlevé avant la caméra"
    rendu_fondu = [int(v[0]) for v in images if 0 < v[5] < 1]
    assert len(rendu_fondu) == rendu_fondu[-1] - rendu_fondu[0] + 1, f"{chemin}: fondu discontinu"
    print(f"{chemin.stem}: {len(images)} images observées, un seul fondu sur {len(rendu_fondu)} images. "
          f"Ancien retour prématuré à l'opaque évité sur {len(defaut_corrige)} images.")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit(f"Usage : {sys.argv[0]} JOURNAL...")
    for fichier in sys.argv[1:]:
        verifier(Path(fichier))
