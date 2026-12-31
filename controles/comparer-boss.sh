#!/bin/bash
set -eu
d=${1:?Dossier temporaire}
ref=${2:?Dépôt original}/source/ferro
jeu=${3:?Dépôt traduit}/source/ferro
mkdir -p "$d"
options=(-std=c++20 -ffp-contract=off -O2 -I"$jeu" -I"$jeu/heritage/moteur/Public")
lier=("$FERRO_RUST_LIB/libricochey.a" "@$(cd "$(dirname "$0")" && pwd)/liens-mac.rsp")
xcrun clang++ "${options[@]}" -DORIGINAL_BOSS="\"$ref/BossVoyage.hpp\"" "$(dirname "$0")/boss-c1.cpp" "${lier[@]}" -o "$d/duel"
"$d/duel"
python3 "$jeu/niveaux.py" "$d/gen"
xcrun clang++ "${options[@]}" -I"$d/gen" "$jeu/Niveaux.cpp" "$jeu/tests/BossVoyage.cpp" "${lier[@]}" -o "$d/test-boss"
"$d/test-boss"
