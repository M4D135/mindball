#!/bin/bash
# Fabrication de la scène de C1 : témoins C++ Mac et Windows intacts contre
# Rust, bit à bit. S'exécute seul après env.sh.
# GRAINE et TAILLE changent les entrées, SCENARIOS en choisit une partie.
# COUVERTURE=1 mesure en plus la part de l'original exécutée ; FAUTES=1 essaie
# des erreurs volontaires.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=$(mktemp -d "${TMPDIR:-/tmp}/scene.XXXXXX")
trap 'rm -rf "${dest:?}"' EXIT
rust="${CARGO_TARGET_DIR:-$ici/../target}/release/examples/scene_c1"
(cd "$ici/.." && cargo build -q --release --locked -p ricochey --features essais --example scene_c1)
graine=${GRAINE:-20261223} taille=${TAILLE:-2}
read -ra scenarios <<<"${SCENARIOS:-unites parties demos voyages syntheses sas limites}"
mac="${TEMOIN_MAC:-${C1_MAC_TEMOIN:?}}/source/ferro"
win="${TEMOIN_WIN:-${C1_WIN_TEMOIN:?}}/source/ferro"
# Les clients de C1 : le Mac est compilé avec ses outils d'atelier, pas Windows.
communes=(-DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1)
atelier=(-DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0)
temoin() { # source/ferro, exécutable, options de compilation, autres sources
    local f=$1 p=$2
    shift 2
    # Niveaux.cpp inclut les tables que son propre script produit.
    python3 -B "$f/niveaux.py" "$p.gen" >/dev/null
    xcrun clang++ -std=c++20 -O2 -ffp-contract=off -fno-access-control -w "${communes[@]}" \
        -I"$p.gen" -I"$f" -I"$f/heritage/moteur/Public" "$ici/scene-c1.cpp" "$f"/{Partie,Simulation,Niveaux,Portes}.cpp \
        "$f/heritage/moteur/Private"/{RicocheyAutoPilotBrain,RicocheySurfaceCatalog}.cpp "$@" -o "$p"
}
profil=("$mac"/{Sauvegarde.mm,Progression.cpp} "$mac/heritage/moteur/Private/RicocheyUserSettings.cpp"
    -framework Foundation -framework Cocoa)
temoin "$mac" "$dest/mac" "${atelier[@]}" "${profil[@]}" & a=$!
temoin "$win" "$dest/win" -DWINDOWS & b=$!
wait $a; wait $b
# Les flux passent par des tubes, sans toucher le disque.
comparer() { # branche, scénario
    local d="$dest/$1-$2" a b
    mkdir "$d"
    mkfifo "$d/c.flux" "$d/r.flux"
    "$dest/$1" "$d/c.flux" "$graine" "$taille" "$2" 2>"$d/valeurs" & a=$!
    "$rust" "$1" "$d/r.flux" "$graine" "$taille" "$2" & b=$!
    cmp "$d/c.flux" "$d/r.flux"
    wait $a; wait $b
    echo "RICOCHEY C1, scène, témoin $1, graine $graine, taille $taille, $2 : $(cat "$d/valeurs") identiques"
}
for branche in mac win; do
    taches=()
    for s in "${scenarios[@]}"; do
        comparer $branche "$s" & taches+=($!)
        # Quatre comparaisons à la fois.
        if [ ${#taches[@]} -ge 4 ]; then wait "${taches[0]}"; taches=("${taches[@]:1}"); fi
    done
    for t in "${taches[@]}"; do wait "$t"; done
done
if [ "${FAUTES:-0}" = 1 ]; then python3 "$ici/scene-fautes.py" "$dest"; fi
if [ "${COUVERTURE:-0}" = 1 ]; then
    temoin "$mac" "$dest/couverture" "${atelier[@]}" "${profil[@]}" -fprofile-instr-generate -fcoverage-mapping
    LLVM_PROFILE_FILE="$dest/profil" "$dest/couverture" /dev/null "$graine" "$taille" "${scenarios[@]}" 2>/dev/null
    temoin "$win" "$dest/couverture-win" -DWINDOWS -fprofile-instr-generate -fcoverage-mapping
    LLVM_PROFILE_FILE="$dest/profil-win" "$dest/couverture-win" /dev/null "$graine" "$taille" "${scenarios[@]}" 2>/dev/null
    for v in "" -win; do
        xcrun llvm-profdata merge "$dest/profil$v" -o "$dest/fusion$v"
        vu=("$dest/couverture$v" "-instr-profile=$dest/fusion$v")
        f=$mac; [ -z "$v" ] || f=$win
        fichiers=("$f"/{Scene,Effets,RealisationDemo,OeilSas,Attract,FormatFenetre}.hpp)
        [ -n "$v" ] || fichiers+=("$f"/{RamureSas,IllusionSol}.hpp)
        xcrun llvm-cov report "${vu[@]}" "${fichiers[@]}" | tee "${SORTIES:-$dest}/scene-couverture$v.txt"
        xcrun llvm-cov show "${vu[@]}" -show-branches=count "${fichiers[@]}" >"${SORTIES:-$dest}/scene-lignes$v.txt"
    done
fi
