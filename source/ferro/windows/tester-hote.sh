#!/usr/bin/env bash
# À lancer sur Mac après construire.sh du jeu Mac. Réutilise les objets
# de cette même construction pour tester le code de l'hôte sans fenêtre.
set -euo pipefail
f="$(cd "$(dirname "$0")/.." && pwd -P)"
out="${1:?Indiquer le dossier de construction Mac contenant obj et semis}"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
p="$f/heritage/moteur"
xcrun clang++ -arch arm64 -mmacosx-version-min=15.0 -std=c++20 -ffp-contract=off -O2 \
    -DRICOCHEY_ESSAI=1 -DRICOCHEY_TRIP=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_VOYAGE_DIRECT=1 \
    -I"$f" -I"$out/obj" -I"$p/Public" -I"$f/essai/semis/include" \
    "$f/windows/Essai.cpp" "$out/obj/"{Simulation,Niveaux,Partie,Portes,Son,Progression,PartieEssai,RicocheyAutoPilotBrain,RicocheyGamepadControls,RicocheyModeCatalog}.cpp.o \
    "$out/semis/libsemis.a" -framework Security -framework CoreFoundation -o "$tmp/essai"
poses=$(python3 -B -c 'import runpy,sys; print(",".join(runpy.run_path(sys.argv[1])["POSES"]))' "$f/windows/parite.py")
for variable in ${!TRIP_@}; do unset "$variable"; done
"$tmp/essai" "$tmp/profil" "$poses"
