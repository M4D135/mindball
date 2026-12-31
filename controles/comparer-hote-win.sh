#!/bin/bash
# Application Windows de C1 : windows/Fenetre.cpp, Manette.hpp, Version.hpp,
# HorlogePas.hpp et EnduranceVoyage.hpp intacts contre Rust (hote_win). Les
# deux côtés vivent dans le même faux Windows (hote-win-monde.cpp) : fenêtre,
# menus, messages, manette, horloge, fichiers. Le flux porte chaque appel à
# Windows, à GDI, à Direct3D et au son, l'état de l'application après chaque
# message, et les fichiers écrits. S'exécute seul après env.sh.
# Rien ne tourne ici sous Windows : voir essai-hote-win.sh pour le PC.
# GRAINE et TAILLE changent les entrées, SCENARIOS en choisit une partie.
# COUVERTURE=1 mesure la part de l'original exécutée ; FAUTES=1 essaie des
# erreurs volontaires ; ABI=1 vérifie les nombres et les structures du faux
# Windows contre MinGW. BAVARD=1 montre les journaux des essais.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=$(mktemp -d "${TMPDIR:-/tmp}/hote-win.XXXXXX")
[ -n "${GARDER:-}" ] || trap 'rm -rf "${dest:?}"' EXIT
cible="${CARGO_TARGET_DIR:-$ici/../target}/release"
rust="${HOTE_WIN_RUST:-}"
if [ -z "$rust" ]; then
    (cd "$ici/.." && cargo build -q --release --locked -p ricochey-natif --features essais --example hote_win_c1)
    rust="$cible/examples/libhote_win_c1.a"
fi
(cd "$ici/.." && cargo build -q --release --locked -p ricochey --bin ressources)
graine=${GRAINE:-20261224} taille=${TAILLE:-1}
read -ra scenarios <<<"${SCENARIOS:-options essais demos endurance pannes gestes vols arrivees derives attentes raretes seule}"
f="${C1_WIN_TEMOIN:?}/source/ferro"
python3 -B "$ici/rendu-dx-ressources.py" "$f" "$cible/ressources" "$dest/res"
printf 'photo' >"$dest/res/bonnes/Pont-R01.jpg"
python3 -B "$f/niveaux.py" "$dest/gen" >/dev/null
# RenduVirages.hpp dessine le banc des virages, absent du jeu : Fenetre.cpp n'en
# prend qu'identifierDXGI, tiré tel quel et servi à la place de l'en-tête.
python3 -B "$ici/rendu-dx-identite.py" "$f/windows/RenduVirages.hpp" "$dest/identite.hpp"
printf '{"version":0,"roots":[{"type":"file","name":"%s","external-contents":"%s"}]}' "$f/windows/RenduVirages.hpp" "$dest/identite.hpp" >"$dest/vue.json"
# Le tableau de bord n'emprunte qu'une fonction à Son.cpp, dont le reste est
# remplacé par des appels notés.
sed -n '/^bool passageBoss(/,/^}/p' "$f/Son.cpp" >"$dest/passage-boss.inc"
grep -q OpeningAdmits "$dest/passage-boss.inc"
# Les drapeaux du client Windows de C1.
drapeaux=(-DRICOCHEY_DEMO_REALISATION_WIN=1 -DRICOCHEY_VIRAGES_LOCAL=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1)
moteur=("$f"/{Partie,Simulation,Niveaux,Portes}.cpp "$f/heritage/moteur/Private"/{RicocheyAutoPilotBrain,RicocheyGamepadControls,RicocheySurfaceCatalog}.cpp)
temoin() { # exécutable, autres options
    local p=$1
    shift
    xcrun clang++ -std=c++20 -O2 -ffp-contract=off -fno-access-control -w -pthread "${drapeaux[@]}" -ivfsoverlay "$dest/vue.json" \
        -I"$ici/faux-hote" -I"$ici" -I"$ici/faux-d3d" -I"$dest" -I"$dest/gen" -I"$f" -I"$f/tests" -I"$f/heritage/moteur/Public" \
        "$ici/hote-win-c1.cpp" "$ici/hote-win-monde.cpp" "${moteur[@]}" "$@" -o "$p" 2>"$p.journal" || { cat "$p.journal"; return 1; }
}
lier() { # exécutable, bibliothèque Rust
    xcrun clang++ -std=c++20 -O2 -w -pthread -I"$ici" "$ici/hote-win-monde.cpp" "$2" "@$ici/liens-mac.rsp" -o "$1"
}
temoin "$dest/temoin" & a=$!
lier "$dest/rust" "$rust" & b=$!
wait $a; wait $b
# Les flux passent par des tubes, sans toucher le disque.
comparer() { # scénario
    local d="$dest/$1" a b
    mkdir "$d"
    mkfifo "$d/c.flux" "$d/r.flux"
    "$dest/temoin" "$d/c.flux" "$1" "$graine" "$taille" "$d/c" "$dest/res/bonnes" 2>"$d/valeurs" & a=$!
    BAVARD='' "$dest/rust" "$d/r.flux" "$1" "$graine" "$taille" "$d/r" "$dest/res/bonnes" 2>"$d/rust" & b=$!
    cmp "$d/c.flux" "$d/r.flux" || { cat "$d/valeurs" "$d/rust"; return 1; }
    wait $a; wait $b
    echo "RICOCHEY C1, application Windows, graine $graine, taille $taille, $1 : $(cat "$d/valeurs") identiques"
}
taches=()
for s in "${scenarios[@]}"; do
    comparer "$s" & taches+=($!)
    # Quatre comparaisons à la fois.
    if [ ${#taches[@]} -ge 4 ]; then wait "${taches[0]}"; taches=("${taches[@]:1}"); fi
done
for s in "${taches[@]}"; do wait "$s"; done
if [ "${ABI:-0}" = 1 ]; then
    xcrun clang++ -std=c++20 -w -I"$ici/faux-hote" -I"$ici/faux-d3d" -fsyntax-only "$ici/abi-hote.cpp"
    "${CXX_WINDOWS:?}" -std=c++20 -fsyntax-only "$ici/abi-hote.cpp"
    echo "En-têtes de Windows : faux et MinGW concordent"
fi
if [ "${COUVERTURE:-0}" = 1 ]; then
    temoin "$dest/couverture" -fprofile-instr-generate -fcoverage-mapping
    for s in "${scenarios[@]}"; do
        LLVM_PROFILE_FILE="$dest/$s.profraw" "$dest/couverture" /dev/null "$s" "$graine" "$taille" "$dest/cc-$s" "$dest/res/bonnes" 2>/dev/null &
    done
    wait
    xcrun llvm-profdata merge "$dest"/*.profraw -o "$dest/fusion"
    fichiers=("$f/windows"/{Fenetre.cpp,EnduranceVoyage.hpp,Manette.hpp,Version.hpp,HorlogePas.hpp})
    vu=("$dest/couverture" "-instr-profile=$dest/fusion")
    xcrun llvm-cov report "${vu[@]}" "${fichiers[@]}" | tee "${SORTIES:-$dest}/hote-win-couverture.txt"
    xcrun llvm-cov show "${vu[@]}" -show-branches=count "${fichiers[@]}" >"${SORTIES:-$dest}/hote-win-lignes.txt"
fi
if [ "${FAUTES:-0}" = 1 ]; then python3 -B "$ici/hote-win-fautes.py" "$dest" "$graine" "$taille"; fi
