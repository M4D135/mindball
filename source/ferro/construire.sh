#!/usr/bin/env bash
set -euo pipefail
f="$(cd "$(dirname "$0")" && pwd)"
out="${1:?Usage: construire.sh dossier-de-sortie}"
mkdir -p "$out"
out="$(cd "$out" && pwd)"
app="$out/Ricochey.app/Contents"
obj="$(mktemp -d)"
trap 'rm -rf "$obj"' EXIT
mkdir -p "$app"/{MacOS,Resources}
u="$f/../unreal"
p="$u/Source/Ricochey"
python3 "$f/niveaux.py" "$obj"
qa=()
if [[ ${RICOCHEY_QA:-0} == 1 ]]; then qa=(-DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0); fi
xcrun clang++ ${qa[@]+"${qa[@]}"} -arch arm64 -std=c++20 -O2 -ffp-contract=off -fobjc-arc -I"$f" -I"$obj" -I"$p/Public" \
    "$f"/{Mac.mm,Menu.mm,Sortie.mm,Simulation.cpp,Niveaux.cpp,Partie.cpp,Portes.cpp,Son.cpp,Progression.cpp,Sauvegarde.mm} "$p"/Private/{RicocheyAutoPilotBrain,RicocheyGamepadControls,RicocheyModeCatalog}.cpp \
    -framework Cocoa -framework Metal -framework MetalKit -framework QuartzCore -framework AudioToolbox -framework GameController -framework ImageIO -framework CoreText \
    -o "$app/MacOS/Ricochey"
cp "$f/moteur/"{Jeu,Composition}.metal "$app/Resources/"
cp "$u/Content/Ricochey/Art/"ricochey_title_{wide,portrait}.png "$app/Resources/"
mkdir -p "$app/Resources/Surfaces"
find "$u/SourceAssets/Surfaces/Generated" -type f \( -name '*_BC.png' -o -name '*_N.png' \) -print0 |
while IFS= read -r -d '' image; do
    dest="$app/Resources/Surfaces/${image##*/}"
    [ -s "$dest" ] && [ "$dest" -nt "$image" ] || sips -Z 512 "$image" --out "$dest" >/dev/null
done
xcrun clang++ -std=c++20 -O2 "$f/moteur/Masques.cpp" -lz -o "$obj/masques"
find "$u/SourceAssets/Surfaces/Generated" -type f -name '*_ORME.png' -print0 |
while IFS= read -r -d '' image; do
    nom="${image##*/}"
    dest="$app/Resources/Surfaces/${nom%.png}.rgba"
    [ -s "$dest" ] && [ "$dest" -nt "$image" ] && [ "$dest" -nt "$f/moteur/Masques.cpp" ] || "$obj/masques" "$image" "$dest"
done
python3 "$f/moteur/maillages.py" "$u/SourceAssets/RicocheyKit/Generated" "$app/Resources/Maillages"
python3 "$f/moteur/environnement.py" "$u/SourceAssets/Env/ricochey_env_neon.hdr" "$app/Resources/Neons.rgba16f"
cat > "$app/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Ricochey</string>
<key>CFBundleIdentifier</key><string>fr.estrasse.ricochey.ferro</string>
<key>CFBundleName</key><string>Ricochey</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.1.2</string>
<key>CFBundleVersion</key><string>3</string>
<key>LSMinimumSystemVersion</key><string>15.0</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
codesign --force --sign - "$out/Ricochey.app"
