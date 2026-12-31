#!/bin/bash
# Paramètres : source/ferro du témoin C1, source/ferro du candidat, dossier temporaire.
# Les deux programmes tournent en même temps et leurs sorties sont comparées en flux.
set -eu
original=$1
candidat=$2
dest=$3
mkdir -p "$dest"
banc="$(cd "$(dirname "$0")" && pwd)/simulation-c1.cpp"
libs=("${FERRO_RUST_LIB:?}/libricochey.a" "@$(cd "$(dirname "$0")" && pwd)/liens-mac.rsp")
for virage in 0 1; do
    flags=(-std=c++20 -O2 -ffp-contract=off -DWITH_DEV_AUTOMATION_TESTS=1 -DUE_BUILD_SHIPPING=0 -DRICOCHEY_QA=1 "-DPARTIES=${PARTIES:-240}")
    if [ $virage = 1 ]; then flags+=(-DRICOCHEY_VOYAGE_VIRAGE=1); fi
    # Le témoin d'origine appelle VirageVoyage.hpp, sans aucun code Rust.
    xcrun clang++ "${flags[@]}" -I"$original" -I"$original/heritage/moteur/Public" "$original/Simulation.cpp" "$banc" -o "$dest/simulation-original-$virage" & a=$!
    xcrun clang++ "${flags[@]}" -I"$candidat" -I"$candidat/heritage/moteur/Public" "$candidat/Simulation.cpp" "$banc" "${libs[@]}" -o "$dest/simulation-rust-$virage" & b=$!
    wait $a; wait $b
    valeurs=$("$dest/simulation-original-$virage" | tee >(cmp - <("$dest/simulation-rust-$virage") >"$dest/ecart-$virage" 2>&1; echo $? >"$dest/code-$virage") | wc -c)
    while [ ! -s "$dest/code-$virage" ]; do sleep 0.1; done
    code=$(cat "$dest/code-$virage"); rm "$dest/code-$virage"
    if [ "$code" != 0 ]; then cat "$dest/ecart-$virage"; exit 1; fi
    test "$valeurs" -gt 100000000
    echo "RICOCHEY C1, simulation, virage=$virage : $((valeurs/8)) valeurs identiques bit à bit"
done
