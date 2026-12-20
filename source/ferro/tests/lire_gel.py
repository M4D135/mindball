#!/usr/bin/env python3
"""Lecture hors ligne du journal circulaire du candidat Windows."""

import argparse
from pathlib import Path


TAILLE = 256
CAPACITE = 1024
ENTETE = ("seq,ms,phase,age_ms,etat,disque,age_disque_ms,pompes,pas,"
          "presentations,pic_present_ms,fin")
CHAMPS = ENTETE.split(",")
VALEURS = {
    "phase": {"init", "pompe", "message", "entrees", "simulation", "rendu",
              "resize", "present", "moteur", "disque", "attente", "repos",
              "boucle", "dialogue", "capture", "sortie"},
    "etat": {"menu", "vol", "pause", "bilan", "reduit", "attente", "erreur", "service"},
    "disque": {"libre", "travail"},
}


def _texte(bloc):
    if len(bloc) != TAILLE or not bloc.endswith(b"\r\n"):
        return ""
    try:
        return bloc[:-2].rstrip(b" ").decode("ascii")
    except UnicodeDecodeError:
        return ""


def _ligne(bloc):
    valeurs = _texte(bloc).split(",")
    if len(valeurs) != len(CHAMPS) or valeurs[0] != valeurs[-1]:
        return None
    ligne = {}
    for champ, valeur in zip(CHAMPS, valeurs):
        if champ in VALEURS:
            if valeur not in VALEURS[champ]:
                return None
            ligne[champ] = valeur
        elif valeur.isdecimal():
            ligne[champ] = int(valeur)
        else:
            return None
    return ligne


def lire(chemin):
    """Renvoie les observations valides par numéro de séquence croissant."""
    lignes = []
    with Path(chemin).open("rb") as fichier:
        if _texte(fichier.read(TAILLE)) != ENTETE:
            raise ValueError("En-tête du journal absent ou incompatible")
        # Un retour à la ligne endommagé ne doit pas décaler les autres cases.
        for _ in range(CAPACITE):
            bloc = fichier.read(TAILLE)
            if not bloc:
                break
            ligne = _ligne(bloc)
            if ligne is not None:
                lignes.append(ligne)
    return sorted(lignes, key=lambda ligne: ligne["seq"])


def resumer(lignes):
    if not lignes:
        print("Aucune observation complète dans le journal.")
        return
    debut, fin = lignes[0], lignes[-1]
    phase = max(lignes, key=lambda l: l["age_ms"])
    travail = [l for l in lignes if l["disque"] == "travail"]
    attente = sum(l["etat"] == "attente" for l in lignes)
    ensemble = sum(l["etat"] == "attente" for l in travail)
    print(f"{len(lignes)} observations valides, séquences {debut['seq']} à {fin['seq']}, "
          f"de {debut['ms']} à {fin['ms']} ms depuis le démarrage du journal.")
    print(f"La phase « {phase['phase']} » a la plus longue durée observée. Elle avait "
          f"déjà duré {phase['age_ms']} ms à la séquence {phase['seq']} (état {phase['etat']}).")
    print(f"Le jeu était en attente sur {attente} relevés, dont {ensemble} pendant un travail disque.")
    if travail:
        disque = max(travail, key=lambda l: l["age_disque_ms"])
        print(f"Le travail disque asynchrone était actif sur {len(travail)} relevés. "
              f"Il durait depuis {disque['age_disque_ms']} ms au plus long "
              f"(séquence {disque['seq']}).")
    else:
        print("Aucun travail disque asynchrone observé.")
    print(f"Les compteurs cumulent {fin['pompes']} tours de pompe Win32, "
          f"{fin['pas']} pas et {fin['presentations']} présentations.")
    pic = max(lignes, key=lambda l: l["pic_present_ms"])
    print(f"Le pic maximal de Present atteint {pic['pic_present_ms']} ms "
          f"sur l’intervalle de la séquence {pic['seq']}.")
    print(f"Au dernier relevé, la phase « {fin['phase']} » durait depuis {fin['age_ms']} ms "
          f"(état {fin['etat']}, disque {fin['disque']}).")
    print("Ces relevés seuls ne permettent pas de conclure à un gel ni à sa cause.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("journal", type=Path, help="fichier CSV du candidat Windows")
    args = parser.parse_args()
    try:
        resumer(lire(args.journal))
    except (OSError, ValueError) as erreur:
        parser.error(str(erreur))


if __name__ == "__main__":
    main()
