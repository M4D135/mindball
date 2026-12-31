#!/bin/bash
: "${REF_FERRO:?charger env.sh}" "${REF_CRONUS:?}"
# Palier A de RICOCHEY : témoins C++ de l'état A intacts contre Rust, bit à
# bit. L'état A est extrait par controles/rico-final/preparer.sh, puis
# partie-c1.cpp est compilé avec -std=c++20 -O2 -ffp-contract=off et les
# options de controles/rico-final/etats.txt (bloc A de chaque plateforme).
# S'exécute seul après env.sh, avec `lourd` devant. GRAINE et TAILLE
# changent les entrées, SCENARIOS en choisit une partie. FAUTES=1 essaie
# des erreurs volontaires (controles/fautes-fin-rico-partie.py).
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=$(mktemp -d "${TMPDIR:-/tmp}/fin-rico-partie.XXXXXX")
trap 'rm -rf "${dest:?}"' EXIT
rust="${CARGO_TARGET_DIR:-$ici/../target}/release/examples/partie_c1"
(cd "$ici/.." && cargo build -q --release --locked -p ricochey --features essais --example partie_c1)
graine=${GRAINE:-20261222} taille=${TAILLE:-4}
read -ra scenarios <<<"${SCENARIOS:-pilote bille_tenue pilote_voyage raccords_virage syntheses portants infinis voyages limites}"
bash "$ici/rico-final/preparer.sh" A mac "$dest/A-mac" >/dev/null
bash "$ici/rico-final/preparer.sh" A win "$dest/A-win" >/dev/null
mac="$dest/A-mac/source/ferro"
win="$dest/A-win/source/ferro"
# Options de compilation du bloc A de etats.txt, sans les drapeaux de
# client (arch, -fobjc-arc, -static, -mwindows) ni ceux que le banc ne
# passe pas : comparer-partie.sh ne passe -DWINDOWS seul au témoin Windows.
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
# Les flux passent par des tubes, sans toucher le disque.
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
    echo "RICOCHEY palier A, partie, témoin $branche, graine $graine, taille $taille, $* : $(cat "$d/valeurs") identiques"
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
if [ "${FAUTES:-0}" = 1 ]; then python3 "$ici/fautes-fin-rico-partie.py" "$dest"; fi
