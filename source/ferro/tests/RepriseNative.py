#!/usr/bin/env python3
"""Qualification de la reprise du Voyage depuis deux vrais processus Metal."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def verifier(executable, hors_ecran=False):
    with tempfile.TemporaryDirectory(prefix="ricochey-profil-ui.", dir="/tmp") as dossier:
        profil = Path(dossier) / "Profil.plist"
        ancien = profil.with_name("Voyage-Prisme.sauve")
        sauvegarde = profil.with_name("Voyage-Prisme-FERRO2.sauve")
        env = {k: v for k, v in os.environ.items()
               if not k.startswith("RICOCHEY_QA_") and k != "RICOCHEY_CAPTURES"}
        env["RICOCHEY_QA_PROFIL"] = str(profil)

        if hors_ecran:
            binary = Path(executable).read_bytes()
            if b"RICOCHEY_QA_HORS_ECRAN" not in binary or b"voyage-ecriture" not in binary:
                raise SystemExit("Binaire QA hors écran requis")
            env["RICOCHEY_QA_HORS_ECRAN"] = "1"

        def jouer(action):
            return subprocess.run([executable, "--essai"],
                                  env={**env, "RICOCHEY_QA_ACTION": action},
                                  capture_output=True, text=True, timeout=90)

        def resultat(essai, code, marqueur):
            print(essai.stdout, end="")
            if hors_ecran and "QA HORS ÉCRAN" not in essai.stdout:
                raise SystemExit(f"Mode hors écran non confirmé : {essai.stderr}")
            if essai.returncode != code or marqueur not in essai.stdout:
                sys.stderr.write(essai.stderr)
                raise SystemExit(f"Échec de la qualification de la reprise : {essai.returncode}")

        # Sans fichier FERRO, le vrai menu reprend l'ancien avec la
        # polarité, le bouclier durable et l'échelle historique.
        avance = b"RICOCHEY-PRISME/1\n105,1,43210,3,8712,1\n"
        ancien.write_bytes(avance)
        resultat(jouer("voyage-reprise"), 0, "section=106 score=43210 vies=3 polarité=1 bouclier=1 ; barème=1 ; correct=1.")
        if ancien.read_bytes() != avance or sauvegarde.exists():
            raise SystemExit("Une reprise classique a modifié le stockage")

        # Départ explicite Nouveau Voyage : écrit un nouveau sas, distinct
        # de celui que l'application stable doit toujours pouvoir reprendre.
        resultat(jouer("voyage-ecriture"), 0, "section=2")
        original = sauvegarde.read_bytes()
        if not original.startswith(b"RICOCHEY-PRISME/2\n1,") or ancien.read_bytes() != avance:
            raise SystemExit("Le premier sas FERRO n'a pas été enregistré sans toucher à l'ancien")
        resultat(jouer("voyage-reprise"), 0, "barème=2 ; correct=1.")
        if sauvegarde.read_bytes() != original or ancien.read_bytes() != avance:
            raise SystemExit("La lecture seule a changé une sauvegarde")

        # Un fichier récent illisible ne disparaît pas et ne déclenche pas
        # automatiquement une reprise différente.
        temoin = b"RICOCHEY-PRISME/2\n1,0,0,"
        sauvegarde.write_bytes(temoin)
        resultat(jouer("voyage-reprise"), 16, "correct=0.")
        if sauvegarde.read_bytes() != temoin or ancien.read_bytes() != avance:
            raise SystemExit("La reprise a écrasé un fichier corrompu ou ancien")
        print("PASS : reprise native au bon sas, octets intacts, témoin corrompu refusé.")


if __name__ == "__main__":
    hors_ecran = sys.argv[1:2] == ["--hors-ecran"]
    if len(sys.argv) != 2 + int(hors_ecran):
        raise SystemExit(f"Usage : {sys.argv[0]} [--hors-ecran] /chemin/Ricochey.app/Contents/MacOS/Ricochey")
    verifier(str(Path(sys.argv[-1]).resolve(strict=True)), hors_ecran)
