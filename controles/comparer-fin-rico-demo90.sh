#!/bin/bash
: "${REF_FERRO:?charger env.sh}" "${REF_CRONUS:?}"
# Démo de 90 secondes (palier B, correctif C de la baie) : témoins C++ intacts
# contre Rust, bit à bit. Le Mac est l'état C (4395a6c, baie ancrée) et
# Windows l'état B (89151c8) : la BaieSpatiale de Windows est identique en C,
# et les autres fichiers touchés par le banc ne changent pas entre B et C.
# S'exécute seul après env.sh, avec `lourd` devant. GRAINE et TAILLE changent
# les entrées, SCENARIOS en choisit une partie. FAUTES=1 essaie des erreurs
# volontaires (controles/fautes-fin-rico-demo90.py).
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=$(mktemp -d "${TMPDIR:-/tmp}/fin-rico-demo90.XXXXXX")
trap 'rm -rf "${dest:?}"' EXIT
rust="${CARGO_TARGET_DIR:-$ici/../target}/release/examples/demo90_c1"
rust_son="${CARGO_TARGET_DIR:-$ici/../target}/release/examples/demo90_son"
(cd "$ici/.." && cargo build -q --release --locked -p ricochey --features essais --example demo90_c1 --example demo90_son)
graine=${GRAINE:-20261222} taille=${TAILLE:-2}
read -ra scenarios <<<"${SCENARIOS:-parcours prise scene baie attract son}"
bash "$ici/rico-final/preparer.sh" C mac "$dest/C-mac" >/dev/null
bash "$ici/rico-final/preparer.sh" B win "$dest/B-win" >/dev/null
mac="$dest/C-mac/source/ferro"
win="$dest/B-win/source/ferro"
# Options de compilation des blocs C-mac et B-win de etats.txt, sans les
# drapeaux de client (arch, -fobjc-arc, -static, -mwindows) : le témoin
# Windows n'a ni -DRICOCHEY_QA=1 ni -DWINDOWS dans ce banc, comme
# comparer-mixeur-c1.sh, sauf que le banc de la scène passe -DWINDOWS.
communes=(-DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1)
atelier=(-DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0)
temoin() { # source/ferro, exécutable, options, autres sources
    local f=$1 p=$2
    shift 2
    python3 -B "$f/niveaux.py" "$p.gen" >/dev/null
    xcrun clang++ -std=c++20 -O2 -ffp-contract=off -fno-access-control -w "${communes[@]}" \
        -I"$p.gen" -I"$f" -I"$f/heritage/moteur/Public" "$@" -o "$p"
}
profil=("$mac"/{Sauvegarde.mm,Progression.cpp} "$mac/heritage/moteur/Private/RicocheyUserSettings.cpp"
    -framework Foundation -framework Cocoa)
temoin "$mac" "$dest/mac" "${atelier[@]}" "$ici/demo90-c1.cpp" "$mac"/{Partie,Simulation,Niveaux,Portes}.cpp \
    "$mac/heritage/moteur/Private"/{RicocheyAutoPilotBrain,RicocheySurfaceCatalog}.cpp "${profil[@]}" & a=$!
temoin "$win" "$dest/win" -DWINDOWS "$ici/demo90-c1.cpp" "$win"/{Partie,Simulation,Niveaux,Portes}.cpp \
    "$win/heritage/moteur/Private"/{RicocheyAutoPilotBrain,RicocheySurfaceCatalog}.cpp & b=$!
# Son.cpp inclut déjà les réglages du joueur.
temoin "$mac" "$dest/son-mac" "${atelier[@]}" "$ici/demo90-son.cpp" "$mac"/{Partie,Simulation,Niveaux}.cpp \
    "$mac/heritage/moteur/Private/RicocheyAutoPilotBrain.cpp" \
    "$mac"/{Sauvegarde.mm,Progression.cpp} -framework Foundation -framework Cocoa & c=$!
temoin "$win" "$dest/son-win" -DWINDOWS "$ici/demo90-son.cpp" "$win"/{Partie,Simulation,Niveaux}.cpp \
    "$win/heritage/moteur/Private/RicocheyAutoPilotBrain.cpp" & d=$!
wait $a; wait $b; wait $c; wait $d
comparer() { # exécutable C++, exécutable Rust, branche, nom, scénario
    local exe_c=$1 exe_r=$2 branche=$3 s=$4 d="$dest/$3-$4" a b
    mkdir "$d"
    mkfifo "$d/c.flux" "$d/r.flux"
    "$exe_c" "$d/c.flux" "$graine" "$taille" "$s" 2>"$d/valeurs" & a=$!
    "$exe_r" "$branche" "$d/r.flux" "$graine" "$taille" "$s" 2>/dev/null & b=$!
    cmp "$d/c.flux" "$d/r.flux"
    wait $a; wait $b
    echo "RICOCHEY démo 90, témoin $branche, graine $graine, taille $taille, $s : $(cat "$d/valeurs") identiques"
}
for branche in mac win; do
    for s in "${scenarios[@]}"; do
        if [ "$s" = son ]; then
            comparer "$dest/son-$branche" "$rust_son" "$branche" "$s"
        else
            comparer "$dest/$branche" "$rust" "$branche" "$s"
        fi
    done
done
if [ "${FAUTES:-0}" = 1 ]; then python3 "$ici/fautes-fin-rico-demo90.py" "$dest"; fi
