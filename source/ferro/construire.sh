#!/usr/bin/env bash
set -euo pipefail
f="$(cd "$(dirname "$0")" && pwd)"
if [[ ${RICOCHEY_CANDIDAT_VOYAGE:-0} == 1 ]]; then export RICOCHEY_VOYAGE_VIRAGE=1; fi
if [[ ${RICOCHEY_VIRAGES_LOCAL:-0} == 1 ]]; then export RICOCHEY_QA=1; fi
if [[ ${RICOCHEY_VOYAGE_VIRAGE:-0} == 1 ]]; then
    [[ ${RICOCHEY_VIRAGES_LOCAL:-0} != 1 ]] || { echo "Deux candidats incompatibles" >&2; exit 2; }
    export RICOCHEY_QA=1
fi
# Cible directe facultative pour éprouver le virage sans les entrées QA.
# Le constructeur de C1 et celui du Store restent séparés de cette cible.
if [[ ${RICOCHEY_VOYAGE_DIRECT:-0} == 1 ]]; then
    [[ ${RICOCHEY_QA:-0} != 1 && ${RICOCHEY_DISTRIBUTION:-direct} == direct ]] || {
        echo "Voyage direct est incompatible avec les essais QA et le Store." >&2
        exit 2
    }
fi
if [[ ${RICOCHEY_KIT_ISOLE:-0} == 1 ]]; then
    [[ ${RICOCHEY_QA:-0} != 1 && ${RICOCHEY_DISTRIBUTION:-direct} == direct && -z ${RICOCHEY_DEVELOPER_ID:-} ]] || {
        echo "Le kit isolé est réservé aux tests locaux, sans canal de distribution." >&2; exit 2
    }
    export RICOCHEY_VOYAGE_DIRECT=1
fi
signature="${RICOCHEY_DEVELOPER_ID:-}"
if [[ -n "$signature" ]]; then
    [[ ${RICOCHEY_QA:-0} != 1 ]] || { echo "Une build QA ne peut pas être signée pour diffusion." >&2; exit 2; }
    security find-identity -v -p codesigning | awk -v id="$signature" '
        /"Developer ID Application: / {
            nom=$0; sub(/^[^"]*"/,"",nom); sub(/"[^"]*$/,"",nom)
            if ($2==id || nom==id) trouve=1
        } END { exit !trouve }
    ' || { echo "Identité Developer ID Application indisponible dans le trousseau." >&2; exit 2; }
fi
distribution="${RICOCHEY_DISTRIBUTION:-direct}"
canal=()
source_maj=("$f/MiseAJour.mm")
case "$distribution" in
    direct) ;;
    store-preflight)
        [[ -z "$signature" && "${RICOCHEY_QA:-0}" != 1 ]] || { echo "Le précontrôle Store exclut QA et la signature Developer ID directe." >&2; exit 2; }
        canal=(-DRICOCHEY_STORE_PREFLIGHT=1)
        source_maj=()
        ;;
    *) echo "Profil de distribution inconnu." >&2; exit 2 ;;
esac
out="${1:?Usage: construire.sh dossier-de-sortie}"
mkdir -p "$out"
out="$(cd "$out" && pwd)"
bundle="$out/Ricochey.app"
if [[ ${RICOCHEY_KIT_ISOLE:-0} == 1 ]]; then
    bundle="$out/Ricochey QA Attentes.app"
    [[ ! -e "$bundle" && ! -L "$bundle" ]] || { echo "Kit déjà présent." >&2; exit 2; }
    canal=(-DRICOCHEY_KIT_ISOLE=1)
    source_maj=()
fi
app="$bundle/Contents"
minimum_macos=15.0
obj="$(mktemp -d)"
trap 'rm -rf "$obj"' EXIT
mkdir -p "$app"/{MacOS,Resources}
heritage="$f/heritage"
p="$heritage/moteur"
python3 "$f/niveaux.py" "$obj"
qa=()
if [[ ${RICOCHEY_VOYAGE_DIRECT:-0} == 1 ]]; then
    qa+=(-DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_VOYAGE_DIRECT=1)
fi
if [[ ${RICOCHEY_QA:-0} == 1 ]]; then qa=(-DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0); fi
if [[ ${RICOCHEY_VIRAGES_LOCAL:-0} == 1 ]]; then qa+=(-DRICOCHEY_VIRAGES_LOCAL=1); fi
if [[ ${RICOCHEY_VOYAGE_VIRAGE:-0} == 1 ]]; then qa+=(-DRICOCHEY_VOYAGE_VIRAGE=1); fi
if [[ ${RICOCHEY_CANDIDAT_VOYAGE:-0} == 1 ]]; then qa+=(-DRICOCHEY_CANDIDAT_VOYAGE=1); fi
xcrun clang++ ${qa[@]+"${qa[@]}"} ${canal[@]+"${canal[@]}"} -arch arm64 -mmacosx-version-min="$minimum_macos" -Werror=unguarded-availability-new -std=c++20 -O2 -ffp-contract=off -fobjc-arc -I"$f" -I"$obj" -I"$p/Public" \
    "$f"/{Mac.mm,Menu.mm,Sortie.mm,Simulation.cpp,Niveaux.cpp,Partie.cpp,Portes.cpp,Son.cpp,Progression.cpp,Sauvegarde.mm} ${source_maj[@]+"${source_maj[@]}"} "$p"/Private/{RicocheyAutoPilotBrain,RicocheyGamepadControls,RicocheyModeCatalog}.cpp \
    -framework Cocoa -framework Metal -framework MetalKit -framework QuartzCore -framework AudioToolbox -framework GameController -framework ImageIO -framework CoreText -framework Security \
    -o "$app/MacOS/Ricochey"
# Le SDK courant ne doit pas devenir silencieusement la version requise.
minimum_binaire=$(xcrun vtool -show-build "$app/MacOS/Ricochey" | awk '$1=="minos" { print $2; exit }')
[[ "$minimum_binaire" == "$minimum_macos" ]] || {
    echo "Version macOS minimale inattendue dans le binaire : ${minimum_binaire:-absente}." >&2; exit 2;
}
cp "$f/ressources/"{Ricochey.icns,Pont-R01.jpg} "$app/Resources/"
cp "$f/moteur/"{Jeu,Composition}.metal "$app/Resources/"
# Les ZIP et les mises à jour sont produits dans un dossier de compilation
# neuf ; ne réintroduire aucun titre ancien si la sortie existait déjà.
rm -f -- "$app/Resources/ricochey_title_wide.png" "$app/Resources/ricochey_title_portrait.png"
mkdir -p "$app/Resources/Surfaces"
find "$heritage/ressources/Surfaces" -type f \( -name '*_BC.png' -o -name '*_N.png' \) -print0 |
while IFS= read -r -d '' image; do
    dest="$app/Resources/Surfaces/${image##*/}"
    [ -s "$dest" ] && [ "$dest" -nt "$image" ] || sips -Z 512 "$image" --out "$dest" >/dev/null
done
xcrun clang++ -std=c++20 -O2 "$f/moteur/Masques.cpp" -lz -o "$obj/masques"
find "$heritage/ressources/Surfaces" -type f -name '*_ORME.png' -print0 |
while IFS= read -r -d '' image; do
    nom="${image##*/}"
    dest="$app/Resources/Surfaces/${nom%.png}.rgba"
    [ -s "$dest" ] && [ "$dest" -nt "$image" ] && [ "$dest" -nt "$f/moteur/Masques.cpp" ] || "$obj/masques" "$image" "$dest"
done
python3 "$f/moteur/maillages.py" "$heritage/ressources/Maillages" "$app/Resources/Maillages"
python3 "$f/moteur/environnement.py" "$app/Resources/Neons.rgba16f"
cat > "$app/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Ricochey</string>
<key>CFBundleIdentifier</key><string>fr.estrasse.ricochey.ferro</string>
<key>CFBundleName</key><string>Ricochey</string>
<key>CFBundleIconFile</key><string>Ricochey.icns</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.1.11</string>
<key>CFBundleVersion</key><string>56</string>
<key>LSApplicationCategoryType</key><string>public.app-category.games</string>
<key>LSMinimumSystemVersion</key><string>$minimum_macos</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
if [[ ${RICOCHEY_VIRAGES_LOCAL:-0} == 1 ]]; then
    plutil -replace CFBundleIdentifier -string fr.estrasse.ricochey.virages.local "$app/Info.plist"
    plutil -replace CFBundleName -string "Ricochey Virages" "$app/Info.plist"
fi
if [[ ${RICOCHEY_VOYAGE_VIRAGE:-0} == 1 ]]; then
    plutil -replace CFBundleIdentifier -string fr.estrasse.ricochey.voyage.local "$app/Info.plist"
    plutil -replace CFBundleName -string "Ricochey Voyage local" "$app/Info.plist"
fi
if [[ ${RICOCHEY_CANDIDAT_VOYAGE:-0} == 1 ]]; then
    plutil -replace CFBundleIdentifier -string fr.estrasse.ricochey.voyage.c1 "$app/Info.plist"
    plutil -replace CFBundleName -string "Ricochey Voyage C1" "$app/Info.plist"
fi
if [[ ${RICOCHEY_KIT_ISOLE:-0} == 1 ]]; then
    plutil -replace CFBundleIdentifier -string fr.estrasse.ricochey.qa.attentes "$app/Info.plist"
    plutil -replace CFBundleName -string "Ricochey QA Attentes" "$app/Info.plist"
fi
if [[ -n "$signature" ]]; then
    codesign --force --options runtime --timestamp --sign "$signature" "$out/Ricochey.app"
    codesign --verify --deep --strict "$out/Ricochey.app"
elif [[ "$distribution" == store-preflight ]]; then
    cat > "$obj/Sandbox.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>com.apple.security.app-sandbox</key><true/>
</dict></plist>
PLIST
    codesign --force --entitlements "$obj/Sandbox.plist" --sign - "$out/Ricochey.app"
    codesign --verify --deep --strict "$out/Ricochey.app"
else
    codesign --force --sign - "$bundle"
fi
