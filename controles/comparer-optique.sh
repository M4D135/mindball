#!/bin/bash
set -eu
d=${1:?Dossier temporaire}
ref=${2:?Dépôt original}/source/ferro
jeu=${3:?Dépôt traduit}/source/ferro
mkdir -p "$d"
options=(-std=c++20 -ffp-contract=off -O2)
lier=("$FERRO_RUST_LIB/libricochey.a" "@$(cd "$(dirname "$0")" && pwd)/liens-mac.rsp")
for mode in droit virage;do
    extra=()
    if [ "$mode" = virage ];then extra=(-DRICOCHEY_VOYAGE_VIRAGE=1);fi
    for implementation in original rust;do
        f="$ref"
        if [ "$implementation" = rust ];then f="$jeu";fi
        xcrun clang++ "${options[@]}" ${extra[@]+"${extra[@]}"} -I"$f" -I"$f/heritage/moteur/Public" "$(dirname "$0")/optique-c1.cpp" "${lier[@]}" -o "$d/masques"
        "$d/masques" >"$d/$mode-$implementation.f32"
    done
    cmp "$d/$mode-original.f32" "$d/$mode-rust.f32"
    echo "$mode, 16 384 scènes, $(($(wc -c <"$d/$mode-rust.f32")/4)) flottants identiques"
done
tests=${4:-"$jeu/tests"}
for test in OptiqueBilles OptiquePassage;do
    xcrun clang++ "${options[@]}" -I"$jeu" -I"$jeu/heritage/moteur/Public" "$tests/$test.cpp" "${lier[@]}" -o "$d/test"
    "$d/test"
done
