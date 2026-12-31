#!/usr/bin/env bash
# Rend les séquences d'essai du son des trips en WAV, sans haut-parleur, puis
# les mesure (essai/trip/tests/SonTrip.cpp). Reconstruit d'abord l'application :
# le son essayé est exactement celui du jeu.
# Usage : [SEMIS=bibliothèque déjà construite] [IMAGES=dossier] essayer.sh dossier-de-sortie [séquence]
# IMAGES : y écrit aussi une image de chaque son (temps, fréquences), en PNG.
set -euo pipefail
f="$(cd "$(dirname "$0")/../../.." && pwd)"
out="${1:?Usage : essayer.sh dossier-de-sortie [séquence]}"
bash "$f/essai/trip/construire.sh" "$out" >/dev/null
out="$(cd "$out" && pwd)"; obj="$out/obj"
semis="${SEMIS:-$out/semis}"
xcrun clang++ -DRICOCHEY_ESSAI=1 -DRICOCHEY_TRIP=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_VOYAGE_DIRECT=1 \
    -arch arm64 -mmacosx-version-min=15.0 -std=c++20 -O2 -ffp-contract=off \
    -I"$f" -I"$obj" -I"$f/heritage/moteur/Public" -I"$semis/include" \
    "$f/essai/trip/tests/SonTrip.cpp" \
    "$obj"/{Son,Partie,Simulation,Niveaux,Portes,PartieEssai,RicocheyAutoPilotBrain}.cpp.o "$semis/libsemis.a" -framework Foundation -framework CoreGraphics -framework CoreText -framework ImageIO -framework AudioToolbox \
    -o "$obj/son-trip"
if [[ -n "${IMAGES:-}" ]]; then mkdir -p "$IMAGES"; export SON_TRIP_IMAGES="$(cd "$IMAGES" && pwd)"; fi
statut=0
"$obj/son-trip" "$out" ${2+"$2"} || statut=$?
if [[ -n "${SON_TRIP_IMAGES:-}" ]]; then
    for b in "$SON_TRIP_IMAGES"/*.bmp; do
        [ -e "$b" ] && sips -s format png "$b" --out "${b%.bmp}.png" >/dev/null && rm -f "$b"
    done
fi
exit "$statut"
