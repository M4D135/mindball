#!/bin/bash
# Deux traductions de C1 liées séparément. Le banc de référence utilise les règles d'origine.
set -eu
original=$1
candidat=$2
dest=$3
mkdir -p "$dest"
controle="$(cd "$(dirname "$0")" && pwd)"
printf '#include "%s/VolumeSphereMobile.hpp"\n#include "%s/VolumeBriqueMobile.hpp"\n#include "%s/VolumeBumper.hpp"\n' "$candidat" "$candidat" "$candidat" > "$dest/Mobiles.hpp"
flags=(-std=c++20 -ffp-contract=off -O2 -DWITH_DEV_AUTOMATION_TESTS=1 -DUE_BUILD_SHIPPING=0 -DRICOCHEY_QA=1)
libs=("${FERRO_RUST_LIB:?}/libricochey.a" "@$(cd "$(dirname "$0")" && pwd)/liens-mac.rsp")
python3 "$original/niveaux.py" "$dest/reference"
python3 "$candidat/niveaux.py" "$dest/nouveau"
orig=(-I"$original" -I"$original/heritage/moteur/Public" -I"$dest/reference" -I"$dest")
nouveau=(-I"$candidat" -I"$candidat/heritage/moteur/Public" -I"$dest/nouveau" -I"${FERRO_RUST_INCLUDE:?}")
if [[ ${PREPARER:-0} == 1 ]]; then
    xcrun clang++ "${flags[@]}" "${orig[@]}" -c "$original/Niveaux.cpp" -o "$dest/Reference.o"
    for u in Niveaux Partie Simulation; do
        xcrun clang++ "${flags[@]}" "${nouveau[@]}" -c "$candidat/$u.cpp" -o "$dest/$u.o"
    done
    xcrun clang++ "${flags[@]}" "${nouveau[@]}" -c "$candidat/heritage/moteur/Private/RicocheyAutoPilotBrain.cpp" -o "$dest/Pilote.o"
    exit 0
fi
if [[ ${REUTILISER:-0} != 1 ]]; then PREPARER=1 bash "$0" "$@"; fi
xcrun clang++ "${flags[@]}" "${orig[@]}" "$controle/ricochey-mobiles.cpp" "$dest/Reference.o" "${libs[@]}" -o "$dest/mobiles"
"$dest/mobiles"
xcrun clang++ "${flags[@]}" "${nouveau[@]}" "$candidat/tests/SphereMobile.cpp" "$dest"/{Simulation,Partie,Niveaux,Pilote}.o "${libs[@]}" -o "$dest/suite"
"$dest/suite"
