#!/bin/bash
# Mixeur, voix et réactions au jeu de C1 : Son.cpp d'origine, Mac puis Windows,
# avec son fil de synthèse et Partie.cpp, contre ricochey::son, bit à bit.
# Aucune sortie audio n'est ouverte : les blocs mélangés sont comparés.
# S'exécute seul après env.sh.
# GRAINE et TAILLE changent les entrées, SCENARIOS en choisit une partie.
# COUVERTURE=1 mesure en plus la part de l'original exécutée. FAUTES=1 essaie à
# la place des erreurs volontaires. MIXEUR_RUST remplace l'exécutable Rust.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=$(mktemp -d "${TMPDIR:-/tmp}/mixeur.XXXXXX")
trap 'rm -rf "${dest:?}"' EXIT
rust=${MIXEUR_RUST:-}
if [ -z "$rust" ]; then
    (cd "$ici/.." && cargo build -q --release --locked -p ricochey --features essais --example mixeur_c1)
    rust="${CARGO_TARGET_DIR:-$ici/../target}/release/examples/mixeur_c1"
fi
graine=${GRAINE:-20261223} taille=${TAILLE:-2}
read -ra scenarios <<<"${SCENARIOS:-partitions socle caps filtres parties reactions limites bords}"
mac="${C1_MAC_TEMOIN:?}/source/ferro"
win="${C1_WIN_TEMOIN:?}/source/ferro"
# Les clients de C1 : le Mac est compilé avec ses outils d'atelier, pas Windows.
communes=(-DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1)
atelier=(-DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0)
temoin() { # source/ferro, exécutable, options de compilation, autres sources
    local f=$1 p=$2
    shift 2
    # Niveaux.cpp inclut les tables que son propre script produit.
    python3 -B "$f/niveaux.py" "$p.gen" >/dev/null
    xcrun clang++ -std=c++20 -O2 -ffp-contract=off -fno-access-control "${communes[@]}" \
        -I"$p.gen" -I"$f" -I"$f/heritage/moteur/Public" "$ici/mixeur-c1.cpp" "$f"/{Partie,Simulation,Niveaux}.cpp \
        "$f/heritage/moteur/Private/RicocheyAutoPilotBrain.cpp" "$@" -o "$p"
}
# Son.cpp inclut déjà les réglages du joueur : le profil du Mac s'y relie.
profil=("$mac"/{Sauvegarde.mm,Progression.cpp} -framework Foundation -framework Cocoa)
if [ "${FAUTES:-0}" = 1 ]; then
    temoin "$mac" "$dest/mac" "${atelier[@]}" "${profil[@]}"
    python3 "$ici/mixeur-c1-fautes.py" "$dest"
    exit
fi
temoin "$mac" "$dest/mac" "${atelier[@]}" "${profil[@]}" & a=$!
temoin "$win" "$dest/win" & b=$!
wait $a; wait $b
# Un banc qui ne finirait pas gênerait toute l'équipe : dix minutes au plus.
borne() { perl -e 'alarm 600; exec @ARGV' "$@"; }
# Les flux passent par des tubes, sans toucher le disque.
comparer() { # branche, scénario
    local branche=$1 s=$2 d="$dest/$1-$2" a b
    mkdir "$d"
    mkfifo "$d/c.flux" "$d/r.flux"
    borne "$dest/$branche" "$d/c.flux" "$graine" "$taille" "$s" 2>"$d/valeurs" & a=$!
    borne "$rust" "$branche" "$d/r.flux" "$graine" "$taille" "$s" 2>/dev/null & b=$!
    cmp "$d/c.flux" "$d/r.flux"
    wait $a; wait $b
    echo "RICOCHEY C1, mixeur, témoin $branche, graine $graine, taille $taille, $s : $(cat "$d/valeurs") identiques"
}
for branche in mac win; do
    taches=()
    for s in "${scenarios[@]}"; do
        comparer $branche "$s" & taches+=($!)
        # Trois comparaisons à la fois.
        if [ ${#taches[@]} -ge 3 ]; then wait "${taches[0]}"; taches=("${taches[@]:1}"); fi
    done
    for t in "${taches[@]}"; do wait "$t"; done
done
# Les trois fils en ordre libre. Rien à comparer : l'ordre de l'original n'est
# pas reproductible. Le fil de sortie ne doit ni réserver ni rendre de mémoire,
# le signal doit rester borné et tout doit s'arrêter.
if [ -z "${MIXEUR_RUST:-}" ]; then
    (cd "$ici/.." && cargo build -q --release --locked -p ricochey --example mixeur_libre)
    borne "${CARGO_TARGET_DIR:-$ici/../target}/release/examples/mixeur_libre" "$graine" 4
fi
if [ "${COUVERTURE:-0}" = 1 ]; then
    temoin "$mac" "$dest/couverture" "${atelier[@]}" "${profil[@]}" -fprofile-instr-generate -fcoverage-mapping
    profils=() taches=()
    for s in "${scenarios[@]}"; do
        LLVM_PROFILE_FILE="$dest/profil-$s" borne "$dest/couverture" /dev/null "$graine" "$taille" "$s" 2>/dev/null &
        taches+=($!) profils+=("$dest/profil-$s")
    done
    for t in "${taches[@]}"; do wait "$t"; done
    xcrun llvm-profdata merge "${profils[@]}" -o "$dest/fusion"
    vu=("$dest/couverture" "-instr-profile=$dest/fusion")
    fichiers=("$mac"/{Son.cpp,PartitionArcade.hpp,HorlogeMusique.hpp,DubGanja.hpp})
    xcrun llvm-cov report "${vu[@]}" "${fichiers[@]}" | tee "${SORTIES:-$dest}/mixeur-couverture.txt"
    xcrun llvm-cov show "${vu[@]}" -show-branches=count "${fichiers[@]}" >"${SORTIES:-$dest}/mixeur-lignes.txt"
fi
