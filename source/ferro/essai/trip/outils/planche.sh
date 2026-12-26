#!/bin/bash
# planche.sh <nom> <colonnes> <largeur d'une vignette> <liste de poses> [largeur] [hauteur]
# Photographie puis assemble photos/$NOM/<nom>.png (outil planche de l'essai des couleurs).
V=${V:-$(git rev-parse --show-toplevel)/travail}   # le dossier de travail : constructions, films, photos
NOM=${NOM:-image}
P=$V/trips/photos/$NOM
rm -rf "$P/$1"
"$(dirname "$0")/poses.sh" "$1" "$4" ${5:-1920} ${6:-1080} | tail -${7:-3}
"$V/essai/obj/planche" "$P/$1.png" $2 $3 "$P/$1"/*.png
