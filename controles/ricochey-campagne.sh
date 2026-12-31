#!/bin/bash
# Contrôles CPU du Voyage fournis avec les branches de développement.
set -euo pipefail
f="$1/source/ferro"
p="$f/heritage/moteur"
d="$2"
mkdir -p "$d"
python3 "$f/niveaux.py" "$d"
args=(-std=c++20 -O2 -ffp-contract=off -pthread -DRICOCHEY_QA=1 -DRICOCHEY_VOYAGE_VIRAGE=1
      -DUE_BUILD_SHIPPING=0 -DWITH_DEV_AUTOMATION_TESTS=1 -I"$f" -I"$f/tests" -I"$p/Public" -I"$d")
objets=()
for fichier in "$f"/{Simulation,Niveaux,Partie,Portes,Son}.cpp "$p/Private/RicocheyAutoPilotBrain.cpp"; do
    obj="$d/$(basename "$fichier" .cpp).o"
    xcrun clang++ "${args[@]}" -c "$fichier" -o "$obj"
    objets+=("$obj")
done
for test in BilleVirageVoyage ServiceCaisseVoyage VueAxeVoyage Voyage ColleSolide;do
    xcrun clang++ "${args[@]}" "$f/tests/$test.cpp" "${objets[@]}" \
        "${FERRO_RUST_LIB:?}/libricochey.a" "@$(cd "$(dirname "$0")" && pwd)/liens-mac.rsp" -o "$d/$test"
    "$d/$test"
done
