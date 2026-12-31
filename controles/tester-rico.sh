#!/bin/bash
# Remplace tester.sh : tests Cargo de ricochey et ricochey-natif, puis les
# bancs du jeu un par un, avec un bilan à la fin.
# Usage : tester-rico.sh [tout|cargo|bancs|NOM_DU_BANC]
# Sans argument : tout. Un seul nom lance seulement ce banc.
set -uo pipefail
ici="$(cd "$(dirname "$0")" && pwd)"
partie="${1:-tout}"
[ $# -le 1 ] || { echo "Usage : tester-rico.sh [tout|cargo|bancs|NOM_DU_BANC]" >&2; exit 2; }
case "$partie" in tout|cargo|bancs) ;; *)
    [ -x "$ici/$partie" ] || [ -f "$ici/$partie" ] || { echo "Banc inconnu : $partie" >&2; exit 2; } ;;
esac
dest="$(mktemp -d "${TMPDIR:-/tmp}/tester-rico.XXXXXX")"
trap 'rm -rf -- "$dest"' EXIT
echecs=()
faits=()

lancer() { # nom, commande…
    local nom="$1"; shift
    echo "--- $nom ---"
    if "$@" >"$dest/$nom.log" 2>&1; then
        faits+=("$nom"); echo "OK $nom"
    else
        echecs+=("$nom"); echo "ÉCHEC $nom :"; tail -5 "$dest/$nom.log" | sed 's/^/    /'
    fi
}

cargo_tests() { (cd "$ici/.." && lourd cargo test --release --locked -p ricochey -p ricochey-natif); }
if [ "$partie" = tout ] || [ "$partie" = cargo ]; then
    lancer cargo-tests cargo_tests
fi

# Bancs du jeu : les quatorze qui lient libricochey.a à un programme C++
# (témoins intacts), plus les ressources et l'application Windows.
# Arguments : dossier temporaire, dépôt témoin, dépôt candidat.
bancs() {
    local d="$dest/$1"
    case "$1" in
        comparer-bonus.sh) bash "$ici/comparer-bonus.sh" "$d" "${C1_MAC_TEMOIN:?}" "${C1_MAC:?}" ;;
        comparer-boss.sh) bash "$ici/comparer-boss.sh" "$d" "${C1_MAC_TEMOIN:?}" "${C1_MAC:?}" ;;
        comparer-bruitages.sh) bash "$ici/comparer-bruitages.sh" "${C1_MAC_TEMOIN:?}/source/ferro" "${C1_MAC:?}/source/ferro" "$d" ;;
        comparer-impacts.sh) bash "$ici/comparer-impacts.sh" "$d" "${C1_MAC_TEMOIN:?}" "${C1_MAC:?}" ;;
        comparer-optique.sh) bash "$ici/comparer-optique.sh" "$d" "${C1_MAC_TEMOIN:?}" "${C1_MAC:?}" ;;
        comparer-pilote.sh) bash "$ici/comparer-pilote.sh" "$d" "${C1_MAC_TEMOIN:?}" "${C1_MAC:?}" ;;
        comparer-raquette.sh) bash "$ici/comparer-raquette.sh" "$d" "${C1_MAC_TEMOIN:?}" "${C1_MAC:?}" ;;
        comparer-simulation.sh) bash "$ici/comparer-simulation.sh" "${C1_MAC_TEMOIN:?}/source/ferro" "${C1_MAC:?}/source/ferro" "$d" ;;
        comparer-son.sh) bash "$ici/comparer-son.sh" "$d" "${C1_MAC_TEMOIN:?}" "${C1_MAC:?}" ;;
        ricochey-campagne.sh) bash "$ici/ricochey-campagne.sh" "${C1_MAC_TEMOIN:?}" "$d" ;;
        ricochey-maillage.sh) bash "$ici/ricochey-maillage.sh" "${C1_MAC_TEMOIN:?}/source/ferro" "${C1_MAC:?}/source/ferro" "$d" ;;
        ricochey-mobiles.sh) bash "$ici/ricochey-mobiles.sh" "${C1_MAC_TEMOIN:?}/source/ferro" "${C1_MAC:?}/source/ferro" "$d" ;;
        ricochey-volumes.sh) bash "$ici/ricochey-volumes.sh" "${C1_MAC_TEMOIN:?}/source/ferro" "${C1_MAC:?}/source/ferro" "$d" ;;
        ricochey-volumes-windows.sh) bash "$ici/ricochey-volumes-windows.sh" "${C1_MAC_TEMOIN:?}/source/ferro" "${C1_WIN:?}/source/ferro" "$d" ;;
        comparer-ressources.sh) bash "$ici/comparer-ressources.sh" "" "" "$d" ;;
        comparer-hote-win.sh) bash "$ici/comparer-hote-win.sh" ;;
        *) echo "Banc inconnu : $1" >&2; return 2 ;;
    esac
}

tous_bancs=(
    comparer-bonus.sh comparer-boss.sh comparer-bruitages.sh comparer-impacts.sh
    comparer-optique.sh comparer-pilote.sh comparer-raquette.sh comparer-simulation.sh
    comparer-son.sh ricochey-campagne.sh ricochey-maillage.sh ricochey-mobiles.sh
    ricochey-volumes.sh ricochey-volumes-windows.sh comparer-ressources.sh
    comparer-hote-win.sh
)

if [ "$partie" = tout ] || [ "$partie" = bancs ]; then
    # libricochey.a (Mac puis Windows) pour les bancs qui le lient.
    lancer libricochey-mac bash -c 'cd "$1" && shift && lourd cargo build --release --locked -p ricochey' _ "$ici/.."
    lancer libricochey-win bash -c 'cd "$1" && shift && lourd cargo build --release --locked --target x86_64-pc-windows-gnu -p ricochey --lib' _ "$ici/.."
    # Ensemble : `lourd` ne donne que quelques places à la fois.
    for banc in "${tous_bancs[@]}"; do
        (lourd bash "$ici/tester-rico.sh" "$banc" >"$dest/$banc.log" 2>&1 || : >"$dest/$banc.echec") &
    done
    wait
    for banc in "${tous_bancs[@]}"; do
        if [ -e "$dest/$banc.echec" ]; then
            echecs+=("$banc"); echo "ÉCHEC $banc :"; tail -5 "$dest/$banc.log" | sed 's/^/    /'
        else
            faits+=("$banc"); echo "OK $banc : $(tail -1 "$dest/$banc.log")"
        fi
    done
elif [ "$partie" != cargo ] && [ "$partie" != tout ]; then
    # Appel récursif d'un banc : exécution directe, sans lourd ni bilan.
    case "$partie" in
        comparer-ressources.sh|comparer-hote-win.sh) bancs "$partie" ;;
        *) bancs "$partie" ;;
    esac
    exit $?
fi

echo "Bilan : ${#faits[@]} réussis, ${#echecs[@]} échecs"
if [ ${#echecs[@]} -gt 0 ]; then
    printf 'Échecs : %s\n' "${echecs[@]}"
    exit 1
fi
