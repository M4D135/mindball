#!/bin/bash
# Moteur Direct3D 11 du client Windows de C1 : windows/Direct3D.hpp,
# Surfaces.hpp, CameraDemo.hpp, Refraction.hpp et identifierDXGI de
# RenduVirages.hpp intacts, devant un faux Direct3D, contre Rust, bit à bit.
# Le flux porte chaque appel à Windows, ses arguments, le contenu des tampons
# et le moment où chaque objet COM est libéré. S'exécute seul après env.sh.
# Aucun pixel n'est dessiné ici : voir essai-warp-rendu-dx.sh pour le PC.
# GRAINE et TAILLE changent les entrées, SCENARIOS en choisit une partie.
# COUVERTURE=1 mesure en plus la part de l'original exécutée ; FAUTES=1 essaie
# des erreurs volontaires ; ABI=1 vérifie les nombres et les structures du faux
# Direct3D contre les en-têtes de MinGW.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=$(mktemp -d "${TMPDIR:-/tmp}/rendu-dx.XXXXXX")
trap 'rm -rf "${dest:?}"' EXIT
cible="${CARGO_TARGET_DIR:-$ici/../target}/release"
rust="${RENDU_DX_RUST:-}"
if [ -z "$rust" ]; then
    (cd "$ici/.." && cargo build -q --release --locked -p ricochey-natif --features essais --example rendu_dx_c1)
    rust="$cible/examples/rendu_dx_c1"
fi
(cd "$ici/.." && cargo build -q --release --locked -p ricochey --bin ressources)
graine=${GRAINE:-20261224} taille=${TAILLE:-1}
read -ra scenarios <<<"${SCENARIOS:-cameras tris visions identites surfaces moteurs ressources pannes syntheses exterieurs limites parties}"
f="${C1_WIN_TEMOIN:?}/source/ferro"
python3 -B "$ici/rendu-dx-ressources.py" "$f" "$cible/ressources" "$dest/res"
python3 -B "$ici/rendu-dx-identite.py" "$f/windows/RenduVirages.hpp" "$dest/rendu-dx-identite.hpp"
# Niveaux.cpp inclut les tables que son propre script produit.
python3 -B "$f/niveaux.py" "$dest/gen" >/dev/null
# Les drapeaux du client Windows de C1.
drapeaux=(-DRICOCHEY_DEMO_REALISATION_WIN=1 -DRICOCHEY_VIRAGES_LOCAL=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1)
temoin() { # exécutable, autres options
    local p=$1
    shift
    xcrun clang++ -std=c++20 -O2 -ffp-contract=off -fno-access-control -w "${drapeaux[@]}" \
        -I"$ici/faux-d3d" -I"$dest" -I"$dest/gen" -I"$f" -I"$f/heritage/moteur/Public" "$ici/rendu-dx-c1.cpp" \
        "$f"/{Partie,Simulation,Niveaux,Portes}.cpp "$f/heritage/moteur/Private"/{RicocheyAutoPilotBrain,RicocheySurfaceCatalog}.cpp \
        "$@" -o "$p" 2>"$p.journal" || { cat "$p.journal"; return 1; }
}
temoin "$dest/temoin" & a=$!
# Option de construction du candidat, absente du paquet ordinaire.
temoin "$dest/temoin-file-courte" -DRICOCHEY_FILE_COURTE=1 & b=$!
wait $a; wait $b
# Les flux passent par des tubes, sans toucher le disque.
comparer() { # témoin, mode de l'exemple Rust, scénario
    local d="$dest/$1-$3" a b
    mkdir "$d" "$d/c" "$d/r"
    mkfifo "$d/c.flux" "$d/r.flux"
    "$dest/$1" "$d/c.flux" "$graine" "$taille" "$dest/res/bonnes" "$d/c" "$3" 2>"$d/valeurs" & a=$!
    "$rust" "$2" "$d/r.flux" "$graine" "$taille" "$dest/res/bonnes" "$d/r" "$3" & b=$!
    cmp "$d/c.flux" "$d/r.flux"
    wait $a; wait $b
    echo "RICOCHEY C1, moteur Direct3D, $1, graine $graine, taille $taille, $3 : $(cat "$d/valeurs") identiques"
}
tous() { # témoin, mode, scénarios
    local t=$1 m=$2 taches=() s
    shift 2
    for s in "$@"; do
        comparer "$t" "$m" "$s" & taches+=($!)
        # Quatre comparaisons à la fois.
        if [ ${#taches[@]} -ge 4 ]; then wait "${taches[0]}"; taches=("${taches[@]:1}"); fi
    done
    for s in "${taches[@]}"; do wait "$s"; done
}
tous temoin faux "${scenarios[@]}"
courte=()
for s in "${scenarios[@]}"; do case $s in moteurs|pannes) courte+=("$s") ;; esac; done
[ ${#courte[@]} -eq 0 ] || tous temoin-file-courte faux-file-courte "${courte[@]}"
if [ "${ABI:-0}" = 1 ]; then
    xcrun clang++ -std=c++20 -I"$ici/faux-d3d" -fsyntax-only "$ici/abi-d3d.cpp"
    "${CXX_WINDOWS:?}" -std=c++20 -fsyntax-only "$ici/abi-d3d.cpp"
    echo "En-têtes Direct3D, DXGI et WIC : faux et MinGW concordent"
fi
if [ "${COUVERTURE:-0}" = 1 ]; then
    fichiers=("$f/windows"/{Direct3D,Surfaces,CameraDemo,Refraction}.hpp "$dest/rendu-dx-identite.hpp")
    for v in "" -file-courte; do
        option=(); [ -z "$v" ] || option=(-DRICOCHEY_FILE_COURTE=1)
        temoin "$dest/couverture$v" -fprofile-instr-generate -fcoverage-mapping ${option[@]+"${option[@]}"}
        mkdir "$dest/travail$v"
        LLVM_PROFILE_FILE="$dest/profil$v" "$dest/couverture$v" /dev/null "$graine" "$taille" "$dest/res/bonnes" \
            "$dest/travail$v" "${scenarios[@]}" 2>/dev/null
        xcrun llvm-profdata merge "$dest/profil$v" -o "$dest/fusion$v"
        vu=("$dest/couverture$v" "-instr-profile=$dest/fusion$v")
        xcrun llvm-cov report "${vu[@]}" "${fichiers[@]}" | tee "${SORTIES:-$dest}/rendu-dx-couverture$v.txt"
        xcrun llvm-cov show "${vu[@]}" -show-branches=count "${fichiers[@]}" >"${SORTIES:-$dest}/rendu-dx-lignes$v.txt"
    done
fi
if [ "${FAUTES:-0}" = 1 ]; then python3 -B "$ici/rendu-dx-fautes.py" "$dest" "$graine" "$taille"; fi
