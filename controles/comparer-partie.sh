#!/bin/bash
# Règles de partie de C1 : témoins C++ Mac et Windows intacts contre Rust, bit
# à bit. S'exécute seul après env.sh.
# GRAINE et TAILLE changent les entrées, SCENARIOS en choisit une partie.
# COUVERTURE=1 mesure en plus la part de l'original exécutée ; FAUTES=1 essaie
# des erreurs volontaires.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=$(mktemp -d "${TMPDIR:-/tmp}/partie.XXXXXX")
trap 'rm -rf "${dest:?}"' EXIT
rust="${CARGO_TARGET_DIR:-$ici/../target}/release/examples/partie_c1"
(cd "$ici/.." && cargo build -q --release --locked -p ricochey --features essais --example partie_c1)
graine=${GRAINE:-20261222} taille=${TAILLE:-4}
read -ra scenarios <<<"${SCENARIOS:-reprises boss arcades campagnes voyages capsules infinis presentations trajets portants syntheses enchainements voisinages raccords commandes limites}"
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
        -I"$p.gen" -I"$f" -I"$f/heritage/moteur/Public" "$ici/partie-c1.cpp" "$f"/{Partie,Simulation,Niveaux}.cpp \
        "$f/heritage/moteur/Private/RicocheyAutoPilotBrain.cpp" "$@" -o "$p"
}
profil=("$mac"/{Sauvegarde.mm,Progression.cpp} "$mac/heritage/moteur/Private/RicocheyUserSettings.cpp"
    -framework Foundation -framework Cocoa)
temoin "$mac" "$dest/mac" "${atelier[@]}" "${profil[@]}" & a=$!
temoin "$win" "$dest/win" -DWINDOWS & b=$!
wait $a; wait $b
# Les flux passent par des tubes, sans toucher le disque. Le journal des
# capsules de la Démo sort à part, en texte.
comparer() { # branche, nom, scénarios
    local branche=$1 d="$dest/$1-$2" a b
    shift 2
    mkdir "$d" "$d/c" "$d/r"
    mkfifo "$d/c.flux" "$d/r.flux"
    "$dest/$branche" "$d/c.flux" "$d/c" "$graine" "$taille" "$@" >"$d/c.journal" 2>"$d/valeurs" & a=$!
    "$rust" "$branche" "$d/r.flux" "$d/r" "$graine" "$taille" "$@" >"$d/r.journal" & b=$!
    cmp "$d/c.flux" "$d/r.flux"
    wait $a; wait $b
    cmp "$d/c.journal" "$d/r.journal"
    echo "RICOCHEY C1, partie, témoin $branche, graine $graine, taille $taille, $* : $(cat "$d/valeurs") identiques"
}
for branche in mac win; do
    taches=()
    for s in "${scenarios[@]}"; do
        comparer $branche "$s" "$s" & taches+=($!)
        # Quatre comparaisons à la fois.
        if [ ${#taches[@]} -ge 4 ]; then wait "${taches[0]}"; taches=("${taches[@]:1}"); fi
    done
    for t in "${taches[@]}"; do wait "$t"; done
done
# Les deux réglages d'atelier de l'original, lus dans l'environnement.
export RICOCHEY_QA_TRAME_TEMOIN=1 RICOCHEY_QA_JOURNAL_LOOT=1
taille=1 comparer mac atelier boss presentations
echo "Journal des capsules : $(wc -l <"$dest/mac-atelier/r.journal") lignes identiques"
unset RICOCHEY_QA_TRAME_TEMOIN RICOCHEY_QA_JOURNAL_LOOT
if [ "${FAUTES:-0}" = 1 ]; then python3 "$ici/partie-fautes.py" "$dest"; fi
if [ "${COUVERTURE:-0}" = 1 ]; then
    temoin "$mac" "$dest/couverture" "${atelier[@]}" "${profil[@]}" -fprofile-instr-generate -fcoverage-mapping
    mkdir "$dest/profils"
    LLVM_PROFILE_FILE="$dest/profil" "$dest/couverture" /dev/null "$dest/profils" "$graine" "$taille" "${scenarios[@]}" 2>/dev/null
    RICOCHEY_QA_TRAME_TEMOIN=1 RICOCHEY_QA_JOURNAL_LOOT=1 LLVM_PROFILE_FILE="$dest/profil2" \
        "$dest/couverture" /dev/null "$dest/profils" "$graine" 1 boss presentations >/dev/null 2>&1
    xcrun llvm-profdata merge "$dest/profil" "$dest/profil2" -o "$dest/fusion"
    vu=("$dest/couverture" "-instr-profile=$dest/fusion")
    fichiers=("$mac"/{Partie.cpp,Partie.hpp,TrajetCouloir.hpp,BossVoyage.hpp,VirageVoyage.hpp,VoyageLootUI.hpp})
    xcrun llvm-cov report "${vu[@]}" "${fichiers[@]}" | tee "${SORTIES:-$dest}/partie-couverture.txt"
    xcrun llvm-cov show "${vu[@]}" -show-branches=count "${fichiers[@]}" >"${SORTIES:-$dest}/partie-lignes.txt"
fi
