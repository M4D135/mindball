#!/bin/bash
# Niveaux de C1 : témoins C++ Mac et Windows intacts contre Rust, bit à bit.
# S'exécute seul après env.sh. COUVERTURE=1 mesure en plus la part de
# l'original exécutée ; FAUTES=1 essaie des erreurs volontaires ; NIVEAUX_RUST désigne un autre exécutable Rust à juger ;
# GRAINES="54 7" et TOURS=400 changent les altérations.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=$(mktemp -d "${TMPDIR:-/tmp}/niveaux.XXXXXX")
trap 'rm -rf "${dest:?}"' EXIT
rust="${NIVEAUX_RUST:-${CARGO_TARGET_DIR:-$ici/../target}/release/examples/niveaux_c1}"
if [ -z "${NIVEAUX_RUST:-}" ]; then
    (cd "$ici/.." && cargo build -q --release --locked -p ricochey --example niveaux_c1)
fi
mots="$ici/niveaux-mots.txt"
tours=${TOURS:-1200}
temoin() { # source/ferro, préfixe des exécutables, options de compilation
    local f=$1 p=$2
    shift 2
    # « livres » reçoit les tables d'origine ; « alteres », les mêmes sans
    # constexpr et suivies de quelques mots. Regles.inc reste intact.
    python3 -B "$f/niveaux.py" "$p.livres.gen"
    mkdir -p "$p.alteres.gen"
    cp "$p.livres.gen/Regles.inc" "$p.alteres.gen/"
    python3 "$ici/niveaux-c1.py" "$f" "$p.alteres.gen/Packs.inc" "$mots"
    for essai in livres alteres; do
        local options=("$@")
        if [ $essai = alteres ]; then options+=(-DALTERES "-DNB_MOTS=$(($(wc -l <"$mots")))"); fi
        xcrun clang++ -std=c++20 -O2 -ffp-contract=off ${options[@]+"${options[@]}"} -I"$p.$essai.gen" -I"$f" \
            -I"$f/heritage/moteur/Public" "$ici/niveaux-c1.cpp" -o "$p.$essai"
    done
}
mac="${C1_MAC_TEMOIN:?}/source/ferro"
win="${C1_WIN_TEMOIN:?}/source/ferro"
(cd "$ici/../arcade" && rustc --edition 2024 build.rs -o "$dest/tables" && OUT_DIR="$dest" "$dest/tables" >/dev/null)
for f in "$mac" "$win"; do
    python3 "$ici/niveaux-c1.py" "$f" "$dest/donnees.rs"
    tail -n +3 "$dest/donnees.rs" | cmp - "$dest/niveaux_donnees.rs"
done
temoin "$mac" "$dest/mac" & a=$!
temoin "$win" "$dest/win" -DWINDOWS & b=$!
wait $a; wait $b
comparer() { # essai, graine, octets attendus au moins
    local lances=() p
    for branche in mac win; do
        "$dest/$branche.$1" "$2" "$tours" >"$dest/$branche.flux" 2>"$dest/$branche.valeurs" &
        lances+=($!)
    done
    "$rust" "$1" "$2" "$tours" >"$dest/rust.flux" &
    lances+=($!)
    for p in "${lances[@]}"; do wait "$p"; done
    test "$(stat -f %z "$dest/mac.flux")" -gt "$3"
    for branche in mac win; do
        cmp "$dest/$branche.flux" "$dest/rust.flux"
        echo "RICOCHEY C1, niveaux $1, graine $2, témoin $branche : $(cat "$dest/$branche.valeurs") valeurs, $(stat -f %z "$dest/rust.flux") octets identiques"
    done
}
for graine in ${GRAINES:-54}; do
    comparer livres "$graine" 25000000
    comparer alteres "$graine" $((tours * 100000))
done
if [ "${FAUTES:-0}" = 1 ]; then python3 "$ici/niveaux-fautes.py" "$dest" "$tours"; fi
if [ "${COUVERTURE:-0}" = 1 ]; then
    temoin "$mac" "$dest/couverture" -fprofile-instr-generate -fcoverage-mapping
    for essai in livres alteres; do
        LLVM_PROFILE_FILE="$dest/$essai.profil" "$dest/couverture.$essai" 54 "$tours" >/dev/null
        xcrun llvm-profdata merge "$dest/$essai.profil" -o "$dest/$essai.fusion"
        vu=("$dest/couverture.$essai" "-instr-profile=$dest/$essai.fusion")
        xcrun llvm-cov report "${vu[@]}" | tee "${SORTIES:-$dest}/niveaux-couverture-$essai.txt"
        xcrun llvm-cov show "${vu[@]}" -show-branches=count >"${SORTIES:-$dest}/niveaux-lignes-$essai.txt"
    done
fi
