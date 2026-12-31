#!/bin/bash
# Socle de C1 : témoins C++ Mac et Windows intacts contre Rust, bit à bit.
# S'exécute seul après env.sh. COUVERTURE=1 mesure en plus la part de
# l'original exécutée ; SOCLE_RUST désigne un autre exécutable Rust à juger ;
# GRAINES="54 7" change les tirages.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=$(mktemp -d "${TMPDIR:-/tmp}/socle.XXXXXX")
trap 'rm -rf "${dest:?}"' EXIT
rust="${SOCLE_RUST:-${CARGO_TARGET_DIR:-$ici/../target}/release/examples/socle_c1}"
if [ -z "${SOCLE_RUST:-}" ]; then
    (cd "$ici/.." && cargo build -q --release --locked -p ricochey --example socle_c1)
fi
temoin() { # source/ferro, exécutable, options de compilation
    local f=$1 programme=$2 p="$1/heritage/moteur"
    shift 2
    python3 "$f/niveaux.py" "$programme.gen"
    # Les deux chargements vivent dans une méthode privée de Partie.cpp : ses
    # lignes sont prélevées telles quelles.
    sed -n '/PowerUp.Kind = Item.Kind.Equals/,/ERicocheyPowerUpKind::Other;/p' "$f/Partie.cpp" >"$programme.gen/Genres.inc"
    sed -n '/^        FRicocheySimMagnet Magnet;/,/Magnet.Strength = /p' "$f/Partie.cpp" >"$programme.gen/Aimants.inc"
    test "$(wc -l <"$programme.gen/Genres.inc")" -eq 16 && test "$(wc -l <"$programme.gen/Aimants.inc")" -eq 7
    xcrun clang++ -std=c++20 -O2 -ffp-contract=off "$@" -I"$programme.gen" -I"$f" -I"$p/Public" -I"$f/heritage/regles" \
        "$ici/socle-c1.cpp" "$f"/{Niveaux,Portes}.cpp \
        "$p"/Private/{RicocheySurfaceCatalog,RicocheyUserSettings,RicocheyAutoPilotBrain}.cpp -o "$programme"
}
mac="${C1_MAC_TEMOIN:?}/source/ferro"
win="${C1_WIN_TEMOIN:?}/source/ferro"
temoin "$mac" "$dest/mac" & a=$!
temoin "$win" "$dest/win" -DWINDOWS & b=$!
wait $a; wait $b
for graine in ${GRAINES:-54}; do
    "$dest/mac" "$graine" >"$dest/mac.flux" 2>"$dest/valeurs" & a=$!
    "$dest/win" "$graine" >"$dest/win.flux" 2>/dev/null & b=$!
    "$rust" "$graine" >"$dest/rust.flux" & c=$!
    wait $a; wait $b; wait $c
    octets=$(stat -f %z "$dest/mac.flux")
    test "$octets" -gt 830000000
    for branche in mac win; do
        cmp "$dest/$branche.flux" "$dest/rust.flux"
        echo "RICOCHEY C1, socle, graine $graine, témoin $branche : $(cat "$dest/valeurs") valeurs, $octets octets identiques"
    done
done
if [ "${COUVERTURE:-0}" = 1 ]; then
    temoin "$mac" "$dest/couverture" -fprofile-instr-generate -fcoverage-mapping
    LLVM_PROFILE_FILE="$dest/profil" "$dest/couverture" >/dev/null
    xcrun llvm-profdata merge "$dest/profil" -o "$dest/profil.fusion"
    vu=("$dest/couverture" "-instr-profile=$dest/profil.fusion")
    xcrun llvm-cov report "${vu[@]}" | tee "${SORTIES:-$dest}/socle-couverture.txt"
    xcrun llvm-cov show "${vu[@]}" -show-branches=count >"${SORTIES:-$dest}/socle-lignes.txt"
fi
