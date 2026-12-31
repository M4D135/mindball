#!/bin/bash
# Paramètres : source/ferro du témoin C1, source/ferro du candidat et répertoire temporaire.
set -eu
original=$1
candidat=$2
dest=$3
mkdir -p "$dest"
printf '#include "%s/VolumeBriqueMobile.hpp"\n#include "%s/VolumeBumper.hpp"\n' "$candidat" "$candidat" > "$dest/Candidat.hpp"
flags=(-std=c++20 -ffp-contract=off -O2 -I"$candidat/heritage/moteur/Public")
libs=("${FERRO_RUST_LIB:?}/libricochey.a" "@$(cd "$(dirname "$0")" && pwd)/liens-mac.rsp")
xcrun clang++ "${flags[@]}" -I"$original" -I"$dest" -I"$candidat" "$(dirname "$0")/ricochey-volumes.cpp" "${libs[@]}" -o "$dest/volumes"
"$dest/volumes"
for nom in VolumeBrique VolumeObstacle; do
    xcrun clang++ "${flags[@]}" -I"$candidat" "$candidat/tests/$nom.cpp" "${libs[@]}" -o "$dest/$nom"
    "$dest/$nom"
done
