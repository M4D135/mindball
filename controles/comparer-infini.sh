#!/bin/bash
# Mode Infini de C1 : témoins C++ Mac et Windows intacts contre Rust, bit à bit.
# S'exécute seul après env.sh. COUVERTURE=1 mesure en plus la part de
# l'original exécutée ; FAUTES=1 essaie des erreurs volontaires.
# GRAINE, TOURS, GRAINES, SECTEURS et ISOLES changent les entrées.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=$(mktemp -d "${TMPDIR:-/tmp}/infini.XXXXXX")
trap 'rm -rf "${dest:?}"' EXIT
rust="${CARGO_TARGET_DIR:-$ici/../target}/release/examples/infini_c1"
(cd "$ici/.." && cargo build -q --release --locked -p ricochey --example infini_c1)
entrees=("${GRAINE:-54}" "${TOURS:-40000}" "${GRAINES:-1100}" "${SECTEURS:-200}" "${ISOLES:-40000}")
temoin() { # source/ferro, exécutable, options de compilation
    local f=$1 p=$2
    shift 2
    # Niveaux.cpp inclut les tables que son propre script produit.
    python3 -B "$f/niveaux.py" "$p.gen"
    xcrun clang++ -std=c++20 -O2 -ffp-contract=off "$@" -I"$p.gen" -I"$f" -I"$f/heritage/moteur/Public" \
        "$ici/infini-c1.cpp" -o "$p"
}
mac="${C1_MAC_TEMOIN:?}/source/ferro"
win="${C1_WIN_TEMOIN:?}/source/ferro"
temoin "$mac" "$dest/mac" & a=$!
temoin "$win" "$dest/win" -DWINDOWS & b=$!
wait $a; wait $b
# Près de 800 Mo par flux : ils passent par des tubes, sans toucher le disque.
for branche in mac win; do
    mkfifo "$dest/temoin.flux" "$dest/rust.flux"
    "$dest/$branche" "${entrees[@]}" >"$dest/temoin.flux" 2>"$dest/valeurs" & a=$!
    "$rust" "$branche" "${entrees[@]}" >"$dest/rust.flux" & b=$!
    cmp "$dest/temoin.flux" "$dest/rust.flux"
    wait $a; wait $b
    rm "$dest/temoin.flux" "$dest/rust.flux"
    echo "RICOCHEY C1, Infini, témoin $branche, entrées ${entrees[*]} : $(cat "$dest/valeurs") identiques"
done
if [ "${FAUTES:-0}" = 1 ]; then python3 "$ici/infini-fautes.py" "$dest"; fi
if [ "${COUVERTURE:-0}" = 1 ]; then
    temoin "$mac" "$dest/couverture" -fprofile-instr-generate -fcoverage-mapping
    LLVM_PROFILE_FILE="$dest/profil" "$dest/couverture" 54 8000 120 100 4000 >/dev/null
    xcrun llvm-profdata merge "$dest/profil" -o "$dest/fusion"
    vu=("$dest/couverture" "-instr-profile=$dest/fusion")
    fichiers=()
    for n in Infini SyncopeInfini CloisonBriques LootEnVol LootRaquette VitrineDemo TrameAmiga; do fichiers+=("$mac/$n.hpp"); done
    xcrun llvm-cov report "${vu[@]}" "${fichiers[@]}" | tee "${SORTIES:-$dest}/infini-couverture.txt"
    xcrun llvm-cov show "${vu[@]}" -show-branches=count "${fichiers[@]}" >"${SORTIES:-$dest}/infini-lignes.txt"
fi
