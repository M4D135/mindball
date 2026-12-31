#!/bin/bash
# Accueil et tableau de bord Windows de C1 : windows/Cockpit.hpp,
# windows/Accueil.hpp et ConsigneVoyage.hpp intacts, devant un faux GDI, contre
# Rust, bit à bit. S'exécute seul après env.sh.
# GRAINE et TAILLE changent les entrées, SCENARIOS en choisit une partie.
# COUVERTURE=1 mesure en plus la part de l'original exécutée ; FAUTES=1 essaie
# des erreurs volontaires ; IMPORTS=1 compare les fonctions de Windows que
# l'original appelle vraiment à celles du faux GDI, et avec LIEN=1 à celles
# qu'importe la mise en œuvre Rust une fois liée pour Windows ; X86=1 refait la
# comparaison avec le témoin compilé pour x86_64, le processeur du client
# Windows, exécuté par Rosetta.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=$(mktemp -d "${TMPDIR:-/tmp}/cockpit-win.XXXXXX")
trap 'rm -rf "${dest:?}"' EXIT
rust="${COCKPIT_RUST:-}"
if [ -z "$rust" ]; then
    (cd "$ici/.." && cargo build -q --release --locked -p ricochey-natif --features essais --example cockpit_win)
    rust="${CARGO_TARGET_DIR:-$ici/../target}/release/examples/cockpit_win"
fi
graine=${GRAINE:-20261223} taille=${TAILLE:-6}
read -ra scenarios <<<"${SCENARIOS:-consignes etats parties accueils limites indefinis}"
f="${C1_WIN_TEMOIN:?}/source/ferro"
# Chaque texte de l'original se retrouve tel quel dans le portage.
python3 -B "$ici/cockpit-win-textes.py"
# Les drapeaux du client Windows de C1.
drapeaux=(-DRICOCHEY_DEMO_REALISATION_WIN=1 -DRICOCHEY_VIRAGES_LOCAL=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1)
# Niveaux.cpp inclut les tables que son propre script produit.
python3 -B "$f/niveaux.py" "$dest/gen" >/dev/null
temoin() { # exécutable, autres options
    local p=$1
    shift
    xcrun clang++ -std=c++20 -O2 -ffp-contract=off -fno-access-control "${drapeaux[@]}" \
        -I"$ici/faux-gdi" -I"$dest/gen" -I"$f" -I"$f/heritage/moteur/Public" "$ici/cockpit-win-c1.cpp" \
        "$f"/{Partie,Simulation,Niveaux,Portes,Son}.cpp "$f/heritage/moteur/Private/RicocheyAutoPilotBrain.cpp" \
        "$@" -o "$p" 2>"$p.journal" || { cat "$p.journal"; return 1; }
}
temoin "$dest/temoin"
# Les flux passent par des tubes, sans toucher le disque.
comparer() { # témoin, scénario
    local d="$dest/$1-$2" a b
    mkdir "$d"
    mkfifo "$d/c.flux" "$d/r.flux"
    "$dest/$1" "$d/c.flux" "$graine" "$taille" "$2" 2>"$d/valeurs" & a=$!
    "$rust" "$d/r.flux" "$graine" "$taille" "$2" & b=$!
    cmp "$d/c.flux" "$d/r.flux"
    wait $a; wait $b
    echo "RICOCHEY C1, accueil et tableau de bord Windows, $1, graine $graine, taille $taille, $2 : $(cat "$d/valeurs") identiques"
}
tous() { # témoin
    local taches=() s t
    for s in "${scenarios[@]}"; do comparer "$1" "$s" & taches+=($!); done
    for t in "${taches[@]}"; do wait "$t"; done
}
tous temoin
if [ "${X86:-0}" = 1 ]; then
    arch -x86_64 /usr/bin/true
    temoin "$dest/temoin-x86" -arch x86_64
    # Hors du domaine défini par C++, ce processeur rend 0x80000000 là où celui
    # du Mac et Rust saturent : le scénario « indefinis » doit s'en écarter, et
    # lui seul.
    indefinis=0 definis=()
    for s in "${scenarios[@]}"; do if [ "$s" = indefinis ]; then indefinis=1; else definis+=("$s"); fi; done
    scenarios=("${definis[@]}")
    tous temoin-x86
    if [ $indefinis = 1 ]; then
        "$dest/temoin-x86" "$dest/x86.flux" "$graine" "$taille" indefinis 2>/dev/null
        "$rust" "$dest/rust.flux" "$graine" "$taille" indefinis
        ! cmp -s "$dest/x86.flux" "$dest/rust.flux"
        echo "indefinis : le témoin x86_64 s'écarte de Rust et du témoin de ce Mac, comme prévu"
        scenarios+=(indefinis)
    fi
fi
if [ "${IMPORTS:-0}" = 1 ]; then bash "$ici/cockpit-win-imports.sh" "$dest"; fi
if [ "${COUVERTURE:-0}" = 1 ]; then
    temoin "$dest/couverture" -fprofile-instr-generate -fcoverage-mapping
    LLVM_PROFILE_FILE="$dest/profil" "$dest/couverture" /dev/null "$graine" "$taille" "${scenarios[@]}" 2>/dev/null
    xcrun llvm-profdata merge "$dest/profil" -o "$dest/fusion"
    vu=("$dest/couverture" "-instr-profile=$dest/fusion")
    fichiers=("$f/windows/Cockpit.hpp" "$f/windows/Accueil.hpp" "$f/ConsigneVoyage.hpp")
    xcrun llvm-cov report "${vu[@]}" "${fichiers[@]}" | tee "${SORTIES:-$dest}/cockpit-win-couverture.txt"
    xcrun llvm-cov show "${vu[@]}" -show-branches=count "${fichiers[@]}" >"${SORTIES:-$dest}/cockpit-win-lignes.txt"
fi
if [ "${FAUTES:-0}" = 1 ]; then python3 -B "$ici/cockpit-win-fautes.py" "$dest"; fi
