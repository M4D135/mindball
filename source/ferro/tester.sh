#!/usr/bin/env bash
# Tests sans écran ni périphérique audio. Compatible avec le bash 3.2 de macOS.
set -euo pipefail
unset CDPATH

if (( $# > 1 )) || [[ ${1-} == -h || ${1-} == --help ]]; then
    echo "Usage : $0 [DOSSIER_DE_COMPILATION]"
    echo "Sans argument, le script crée puis supprime un dossier temporaire."
    if (( $# > 1 )); then exit 2; fi
    exit 0
fi

ferro=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
ricochey="$ferro/../unreal/Source/Ricochey"
if [[ -n ${1-} ]]; then
    # Garder les objets de test séparés de ceux du jeu livré.
    mkdir -p -- "$1/tests-ferro"
    build=$(cd -- "$1/tests-ferro" && pwd -P)
else
    build=$(mktemp -d "${TMPDIR:-/tmp}/ricochey.XXXXXXXX")
    trap 'rm -rf -- "$build"' EXIT
fi

cxx=${CXX:-c++}
options=(
    -std=c++20 -O2 -ffp-contract=off -pthread
    -DWITH_DEV_AUTOMATION_TESTS=1 -DUE_BUILD_SHIPPING=0
    -I"$ferro" -I"$ferro/tests" -I"$ricochey/Public" -I"$build"
)
echo "Préparation des packs de niveaux"
python3 "$ferro/niveaux.py" "$build"

# Les cinq suites ont chacune un main. Elles partagent les objets de jeu.
echo "Compilation des tests avec $cxx"
pids=()
for unite in Simulation Niveaux Partie Son; do
    "$cxx" "${options[@]}" -c "$ferro/$unite.cpp" -o "$build/$unite.o" &
    pids+=("$!")
done
"$cxx" "${options[@]}" -c "$ricochey/Private/RicocheyAutoPilotBrain.cpp" -o "$build/Pilote.o" &
pids+=("$!")

attendre_compilations() {
    local pid statut=0
    for pid in "${pids[@]}"; do
        wait "$pid" || statut=1
    done
    return "$statut"
}
attendre_compilations

jeu=("$build/Simulation.o" "$build/Niveaux.o" "$build/Partie.o" "$build/Pilote.o")
pids=()
for suite in Simulation Niveaux Partie Son Camera; do
    case "$suite" in
        Simulation|Niveaux) objets=("$build/$suite.o") ;;
        Partie) objets=("${jeu[@]}") ;;
        Camera) objets=("${jeu[@]}" "$build/Son.o") ;;
        Son) objets=("${jeu[@]}" "$build/Son.o") ;;
    esac
    "$cxx" "${options[@]}" "$ferro/tests/$suite.cpp" "${objets[@]}" -o "$build/test-$suite" &
    pids+=("$!")
done
attendre_compilations

statut=0
for suite in Simulation Niveaux Partie Son Camera; do
    printf '\n--- %s ---\n' "$suite"
    "$build/test-$suite" || statut=1
done
exit "$statut"
