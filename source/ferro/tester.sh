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
ricochey="$ferro/heritage/moteur"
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
    -DWITH_DEV_AUTOMATION_TESTS=1 -DUE_BUILD_SHIPPING=0 -DRICOCHEY_QA=1
    -I"$ferro" -I"$ferro/tests" -I"$ricochey/Public" -I"$build"
)
echo "Préparation des packs de niveaux"
python3 "$ferro/niveaux.py" "$build"

# Les neuf suites ont chacune un main. Elles partagent les objets de jeu.
echo "Compilation des tests avec $cxx"
pids=()
for unite in Simulation Niveaux Partie Son Portes; do
    "$cxx" "${options[@]}" -c "$ferro/$unite.cpp" -o "$build/$unite.o" &
    pids+=("$!")
done
"$cxx" "${options[@]}" -c "$ricochey/Private/RicocheyAutoPilotBrain.cpp" -o "$build/Pilote.o" &
pids+=("$!")

"$cxx" "${options[@]}" -c "$ricochey/Private/RicocheyGamepadControls.cpp" -o "$build/Manette.o" &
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
for suite in Simulation Niveaux Partie Son Camera FormatFenetre Portes Manette Attract Presentation RealisationDemo Effets Arcade Horloge Coque Infini EnduranceInfini SyncopeInfini Voyage BossVoyage PlaytestVoyage Serre ReliefParoi CockpitMetal OptiqueBilles OptiquePassage NavetteR01 OuvertureNavette VitrailVortex PrismeFractal TranseConte ObjetsBonus IllusionSol GalerieVitree CloisonBriques TrajetCouloir VolumeCouloir CollisionCouloir BilleMonde ChallengerVirages SasMobileVirage AscenseurDefi AscenseurNavette NavetteVolumeNatif ParcoursVolume CoqueDecalage TrameAmiga DubRespiration ChoixRealite OeilSas RamureSas ChampOpaque ServiceBalle VolumeObstacle SphereMobile RaccordBalle RaccordAudio ColleSolide BilleLibreSas; do
    case "$suite" in
        BossVoyage) objets=("$build/Niveaux.o") ;;
        Simulation|Niveaux) objets=("$build/$suite.o") ;;
        Partie|Presentation|RealisationDemo|OuvertureNavette|VitrailVortex|TrajetCouloir|CollisionCouloir|CoqueDecalage|ChampOpaque|SphereMobile|RaccordBalle|ColleSolide|BilleLibreSas) objets=("${jeu[@]}") ;;
        OeilSas|RamureSas|ServiceBalle) objets=("${jeu[@]}" "$ricochey/Private/RicocheySurfaceCatalog.cpp") ;;
        Camera|FormatFenetre|GalerieVitree|ObjetsBonus|ChoixRealite) objets=("${jeu[@]}" "$build/Son.o") ;;
        DubRespiration) objets=("${jeu[@]}" "$build/Son.o") ;;
        TrameAmiga) objets=("${jeu[@]}" "$build/Portes.o" "$build/Son.o") ;;
        Portes|VolumeCouloir) objets=("$build/Portes.o" "$build/Niveaux.o") ;;
        BilleMonde|ChallengerVirages|SasMobileVirage|AscenseurDefi|AscenseurNavette|NavetteVolumeNatif|ParcoursVolume) objets=("$build/Simulation.o" "$build/Niveaux.o" "$build/Portes.o") ;;
        Manette) objets=("$build/Manette.o") ;;
        Attract|Horloge|Serre|ReliefParoi|CockpitMetal|OptiqueBilles|VolumeObstacle) objets=() ;;
        RaccordAudio) objets=("${jeu[@]}" "$build/Son.o") ;;
        Effets) objets=("${jeu[@]}" "$build/Son.o" "$build/Manette.o") ;;
        Arcade|Coque|Infini|EnduranceInfini|SyncopeInfini|Voyage|PlaytestVoyage|CloisonBriques) objets=("${jeu[@]}" "$build/Son.o") ;;
        Son) objets=("${jeu[@]}" "$build/Son.o") ;;
    esac
    "$cxx" "${options[@]}" "$ferro/tests/$suite.cpp" ${objets[@]+"${objets[@]}"} -o "$build/test-$suite" &
    pids+=("$!")
done
attendre_compilations

statut=0
for suite in Simulation Niveaux Partie Son Camera FormatFenetre Portes Manette Attract Presentation RealisationDemo Effets Arcade Horloge Coque Infini EnduranceInfini SyncopeInfini Voyage BossVoyage PlaytestVoyage Serre ReliefParoi CockpitMetal OptiqueBilles OptiquePassage NavetteR01 OuvertureNavette VitrailVortex PrismeFractal TranseConte ObjetsBonus IllusionSol GalerieVitree CloisonBriques TrajetCouloir VolumeCouloir CollisionCouloir BilleMonde ChallengerVirages SasMobileVirage AscenseurDefi AscenseurNavette NavetteVolumeNatif ParcoursVolume CoqueDecalage TrameAmiga DubRespiration ChoixRealite OeilSas RamureSas ChampOpaque ServiceBalle VolumeObstacle SphereMobile RaccordBalle RaccordAudio ColleSolide BilleLibreSas; do
    printf '\n--- %s ---\n' "$suite"
    "$build/test-$suite" || statut=1
done
# Les deux entrées publiques et le codec d’essai Voyage sont vérifiés séparément.
"$cxx" "${options[@]}" "$ferro/tests/LootEnVol.cpp" "${jeu[@]}" -o "$build/test-LootEnVol"
"$build/test-LootEnVol" || statut=1
"$cxx" "${options[@]}" "$ferro/tests/LootRaquette.cpp" "${jeu[@]}" -o "$build/test-LootRaquette"
"$build/test-LootRaquette" || statut=1
"$cxx" "${options[@]}" "$ferro/tests/PresentationLoot.cpp" "$build/Son.o" "${jeu[@]}" -o "$build/test-PresentationLoot"
"$build/test-PresentationLoot" || statut=1
"$cxx" "${options[@]}" "$ferro/tests/PresentationFidele.cpp" "${jeu[@]}" -o "$build/test-PresentationFidele"
"$build/test-PresentationFidele" || statut=1
"$cxx" "${options[@]}" "$ferro/tests/RepriseLootVol.cpp" "$build/Niveaux.o" -o "$build/test-RepriseLootVol"
"$build/test-RepriseLootVol" || statut=1
"$cxx" "${options[@]}" "$ferro/tests/RouteVoyage.cpp" -o "$build/test-RouteVoyage"
"$build/test-RouteVoyage" || statut=1
if [[ $(uname -s) == Darwin ]]; then
    "$cxx" "${options[@]}" -fobjc-arc "$ferro/tests/Accueil.mm" "$build/Son.o" "${jeu[@]}" \
        "$ricochey/Private/RicocheyModeCatalog.cpp" \
        -framework Foundation -framework CoreGraphics -framework CoreText -framework ImageIO \
        -o "$build/test-Accueil"
    "$build/test-Accueil" || statut=1
    "$cxx" "${options[@]}" -fobjc-arc "$ferro/tests/RouteVoyageProfil.mm" "$ferro/Sauvegarde.mm" \
        "$ferro/Progression.cpp" "$build/Son.o" "${jeu[@]}" -framework Foundation -o "$build/test-RouteVoyageProfil"
    port=$(mktemp -d "$build/test-route-voyage.XXXXXXXX")
    "$build/test-RouteVoyageProfil" "$port/profil.plist" neuf && \
        "$build/test-RouteVoyageProfil" "$port/profil.plist" redemarrage || statut=1
    ancien=$(mktemp -d "$build/test-ancien-v3.XXXXXXXX")
    "$build/test-RouteVoyageProfil" "$ancien/profil.plist" ancienne-v3 && \
        "$build/test-RouteVoyageProfil" "$ancien/profil.plist" ancienne-v3-redemarrage || statut=1
    exe="$build/test-Profil"
    "$cxx" "${options[@]}" -fobjc-arc "$ferro/tests/Profil.mm" "$ferro/Sauvegarde.mm" \
        "$ferro/Progression.cpp" "$build/Son.o" "${jeu[@]}" -framework Foundation -o "$exe"
    essai=$(mktemp -d "$build/test-profil.XXXXXXXX")
    "$exe" "$essai/profil.plist" ecrire && "$exe" "$essai/profil.plist" charger &&
        "$exe" "$essai/profil.plist" records-separes &&
        "$exe" "$essai/profil.plist" voyage-ecrire && "$exe" "$essai/profil.plist" voyage-relire &&
        "$exe" "$essai/profil.plist" voyage-coexistence &&
        "$exe" "$essai/profil.plist" voyage-corrompu &&
        "$exe" "$essai/corrompu.plist" corruption || statut=1
    "$cxx" "${options[@]}" -fobjc-arc "$ferro/tests/VoyageLoot.mm" "$ferro/Sauvegarde.mm" \
        "$ferro/Progression.cpp" "$build/Son.o" "${jeu[@]}" -framework Foundation -o "$build/test-VoyageLoot"
    essai=$(mktemp -d "$build/test-voyage-loot.XXXXXXXX")
    "$build/test-VoyageLoot" "$essai/profil.plist" ecrire &&
        "$build/test-VoyageLoot" "$essai/profil.plist" relire || statut=1
fi
python3 "$ferro/tests/Masques.py" "$cxx" || statut=1
python3 "$ferro/tests/Environnement.py" || statut=1
python3 "$ferro/tests/VolumeObstacle.py" "$cxx" || statut=1
python3 "$ferro/tests/VolumeBrique.py" "$cxx" || statut=1
python3 "$ferro/tests/VolumeBumper.py" || statut=1
exit "$statut"
