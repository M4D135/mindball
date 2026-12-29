#!/bin/bash
# poses.sh <sous-dossier de photos/$NOM> <liste de poses> [largeur] [hauteur]
# Photographie des états de trip forcés (voir ../Poses.mm), hors écran, sans son.
# Pour travailler vite sur les nuanceurs : Jeu.metal est recopié dans l'application
# et les fichiers des trips sont lus dans la copie de travail, sans recompiler.
# NOM : nom de l'atelier (image par défaut). Les variables TRIP_POSES_* passent telles quelles.
V=${V:-$(git rev-parse --show-toplevel)/travail}   # le dossier de travail : constructions, films, photos
NOM=${NOM:-image}
S=$V/trips/lots/$NOM/source/ferro
JEU=$(sed -n 's/^#define TRIP_NOM "\(.*\)".*/\1/p' "$S/essai/trip/Nom.hpp")
A="$V/trips/sortie/$NOM/$JEU.app/Contents"
cp "$S/moteur/Jeu.metal" "$A/Resources/"
bash "$S/ressources-ferro.sh" composition "$S/moteur/Titre.metal" > "$A/Resources/Composition.metal"
export RICOCHEY_TRIP_NUANCEURS="${RICOCHEY_TRIP_NUANCEURS-$S/essai/trip}"
CFFIXED_USER_HOME=$V/trips/domicile/$NOM "$A/MacOS/$JEU" --poses "$V/trips/photos/$NOM/$1" "$2" ${3:-1920} ${4:-1080}
