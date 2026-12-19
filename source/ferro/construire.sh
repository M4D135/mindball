#!/usr/bin/env bash
set -euo pipefail
f="$(cd "$(dirname "$0")" && pwd)"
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
out="${1:?Usage: construire.sh dossier-de-sortie}"
mkdir -p "$out"
out="$(cd "$out" && pwd)"
app="$out/Ricochey.app/Contents"
obj="$(mktemp -d)"
trap 'rm -rf "$obj"' EXIT
mkdir -p "$app"/{MacOS,Resources}
heritage="$f/heritage"
p="$heritage/moteur"
python3 "$f/niveaux.py" "$obj"
qa=()
if [[ ${RICOCHEY_QA:-0} == 1 ]]; then qa=(-DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0); fi
xcrun clang++ ${qa[@]+"${qa[@]}"} -arch arm64 -std=c++20 -O2 -ffp-contract=off -fobjc-arc -I"$f" -I"$obj" -I"$p/Public" \
    "$f"/{Mac.mm,Menu.mm,Sortie.mm,Simulation.cpp,Niveaux.cpp,Partie.cpp,Portes.cpp,Son.cpp,Progression.cpp,Sauvegarde.mm,MiseAJour.mm} "$p"/Private/{RicocheyAutoPilotBrain,RicocheyGamepadControls,RicocheyModeCatalog}.cpp \
    -framework Cocoa -framework Metal -framework MetalKit -framework QuartzCore -framework AudioToolbox -framework GameController -framework ImageIO -framework CoreText -framework Security \
    -o "$app/MacOS/Ricochey"
cp "$f/ressources/Ricochey.icns" "$app/Resources/"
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
cat > "$app/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Ricochey</string>
<key>CFBundleIdentifier</key><string>fr.estrasse.ricochey.ferro</string>
<key>CFBundleName</key><string>Ricochey</string>
<key>CFBundleIconFile</key><string>Ricochey.icns</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.1.4</string>
<key>CFBundleVersion</key><string>9</string>
<key>LSMinimumSystemVersion</key><string>15.0</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
if [[ -n "$signature" ]]; then
    codesign --force --options runtime --timestamp --sign "$signature" "$out/Ricochey.app"
    codesign --verify --deep --strict "$out/Ricochey.app"
else
    codesign --force --sign - "$out/Ricochey.app"
fi
