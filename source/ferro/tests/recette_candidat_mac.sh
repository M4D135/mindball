#!/bin/bash
# CPU arm64, sans lancement de Ricochey.app. Compatible avec bash 3.2 de macOS.
set -euo pipefail
umask 077
unset CDPATH RICOCHEY_QA_TRAME_TEMOIN RICOCHEY_QA_JOURNAL_LOOT RICOCHEY_TEST_TRACE_DEMO
if [[ $# != 1 || -z ${1-} || -L ${1-} ]]; then
    echo "Usage : $0 DOSSIER_DE_PREUVES_VIERGE" >&2
    exit 2
fi
ferro=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
moteur="$ferro/heritage/moteur"
mkdir -p -- "$1"
cd -- "$1"
if [[ -n $(ls -A .) ]]; then
    echo "Refus de réutiliser un dossier de preuves occupé." >&2
    exit 2
fi
base=$PWD
mkdir bin objets temporaires journaux temoins
export TMPDIR="$base/temporaires" CLANG_MODULE_CACHE_PATH="$base/temporaires/modules"
export RICOCHEY_QA=1 RICOCHEY_VOYAGE_VIRAGE=1
cxx=$(xcrun --find clang++)
options=(-isysroot "$(xcrun --sdk macosx --show-sdk-path)" -arch arm64 -mmacosx-version-min=15.0 -std=c++20 -O2 -ffp-contract=off -pthread
         -UNDEBUG -DWITH_DEV_AUTOMATION_TESTS=1 -DUE_BUILD_SHIPPING=0
         -DRICOCHEY_QA=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1
         -I"$ferro" -I"$ferro/tests" -I"$moteur/Public" -I"$base/objets")
{
    date -u '+%Y-%m-%dT%H:%M:%SZ'
    sw_vers
    "$cxx" --version
    python3 --version
    printf '%s\n' "${options[@]}"
} > journaux/environnement.log
python3 -B "$ferro/niveaux.py" objets

# Attendre chaque compilateur, y compris en cas d'échec d'une autre unité.
pids=()
noms=()
attendre_compilations(){
    local i retour=0
    for ((i=0;i<${#pids[@]};i++)); do
        if ! wait "${pids[i]}"; then
            cat "journaux/compilation-${noms[i]}.log" >&2
            retour=1
        fi
    done
    pids=()
    noms=()
    return "$retour"
}
compiler(){
    local nom=$1
    shift
    "$cxx" "${options[@]}" "$@" > "journaux/compilation-$nom.log" 2>&1 &
    pids+=("$!")
    noms+=("$nom")
    if (( ${#pids[@]} == 4 )); then attendre_compilations; fi
}
jeu=()
for unite in Simulation Niveaux Partie Portes Son RicocheyAutoPilotBrain; do
    source="$ferro/$unite.cpp"
    if [[ $unite == RicocheyAutoPilotBrain ]]; then source="$moteur/Private/$unite.cpp"; fi
    compiler "$unite" -c "$source" -o "objets/$unite.o"
    jeu+=("objets/$unite.o")
done
compiler Progression -c "$ferro/Progression.cpp" -o objets/Progression.o
compiler Sauvegarde -fobjc-arc -c "$ferro/Sauvegarde.mm" -o objets/Sauvegarde.o
attendre_compilations

suites=(Voyage BilleVirageVoyage BilleDroite RaccordsMonde ReliefOnde ReliefParoi ReliefPorte ParcoursVisions SonVisions PrisesVisions BossVoyage Rythme IntegraleVoyage ColleContours ServiceCaisseVoyage VueAxeVoyage ColleSolide FormatFenetre
        LootEnVol LootRaquette RepriseLootVol RouteVoyage
        DecisionInfini RetourSasInfini AttentesVoyage Infini SyncopeInfini RaccordsSyncope DiversiteInfini ParcoursInfini VueInfini DemoContinue
        Presentation PresentationFidele PresentationLoot RealisationDemo PiloteVoyage ViseePorteMobile)
for suite in "${suites[@]}"; do
    compiler "$suite" "$ferro/tests/$suite.cpp" "${jeu[@]}" -o "bin/$suite"
done
compiler Accueil -fobjc-arc "$ferro/tests/Accueil.mm" "${jeu[@]}" "$moteur/Private/RicocheyModeCatalog.cpp" \
    -framework Foundation -framework CoreGraphics -framework CoreText -framework ImageIO -o bin/Accueil
for suite in ProfilVirageVoyage VoyageLoot RouteVoyageProfil; do
    compiler "$suite" -fobjc-arc "$ferro/tests/$suite.mm" objets/Progression.o objets/Sauvegarde.o \
        "${jeu[@]}" -framework Foundation -o "bin/$suite"
done
attendre_compilations

# Les sauvegardes ne sortent pas du répertoire d'essai. ProfilVirageVoyage
# ouvre un chemin relatif, les deux autres suites prennent un chemin explicite.
cd temoins
mkdir voyage route ancien
export RICOCHEY_TEST_TRACE_DEMO="$PWD"
bilan="$base/resultats.tsv"
printf 'controle\tstatut\n' > "$bilan"
statut=0
executer(){
    local nom=$1 exe=$2
    shift 2
    local journal="$base/journaux/$nom.log"
    echo "--- $nom"
    if "$base/bin/$exe" "$@" > "$journal" 2>&1; then
        printf '%s\tOK\n' "$nom" >> "$bilan"
        tail -n 2 "$journal"
    else
        printf '%s\tECHEC\n' "$nom" >> "$bilan"
        tail -n 20 "$journal" >&2
        statut=1
        return 1
    fi
}
for suite in "${suites[@]}" ProfilVirageVoyage; do
    executer "$suite" "$suite" || statut=1
done
mkdir "$base/captures" cockpit
executer Accueil Accueil "$base/captures" || statut=1
cp "$base"/captures/Cockpit-Effacement-*.png cockpit/
executer Balayage PiloteVoyage --balayage || statut=1
reouvrir(){
    local suite=$1 fichier="$PWD/$2/profil.plist"
    if executer "$suite-$3" "$suite" "$fichier" "$3"; then
        executer "$suite-$4" "$suite" "$fichier" "$4" || statut=1
    fi
}
reouvrir VoyageLoot voyage ecrire relire
reouvrir RouteVoyageProfil route neuf redemarrage
reouvrir RouteVoyageProfil ancien ancienne-v3 ancienne-v3-redemarrage
cd "$base"
if (( statut != 0 )); then exit "$statut"; fi
shasum -a 256 bin/* temoins/*.trace temoins/ProfilVirageVoyage-*/*.sauve > empreintes.txt
printf 'Contrôles CPU réussis (%s étapes). Résultats dans %s\n' "$(grep -c 'OK$' "$bilan")" "$base"
