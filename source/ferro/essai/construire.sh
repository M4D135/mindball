#!/usr/bin/env bash
# Construit « Ricochey Essai.app », à part du jeu : autre nom, autre identifiant,
# autre dossier de sauvegarde, sans mise à jour. Compilation par fichier.
set -euo pipefail
f="$(cd "$(dirname "$0")/.." && pwd)"
semis="${SEMIS:?dossier de la bibliothèque et de son en-tête}"
out="${1:?Usage : construire.sh dossier-de-sortie}"
mkdir -p "$out/obj"; out="$(cd "$out" && pwd)"; obj="$out/obj"
heritage="$f/heritage"; p="$heritage/moteur"
bundle="$out/Ricochey Essai.app"; app="$bundle/Contents"
mkdir -p "$app"/{MacOS,Resources/Surfaces}
drapeaux=(-DRICOCHEY_ESSAI=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_VOYAGE_DIRECT=1
    -arch arm64 -mmacosx-version-min=15.0 -Werror=unguarded-availability-new
    -std=c++20 -O2 -ffp-contract=off -fobjc-arc -I"$f" -I"$obj" -I"$p/Public" -I"$semis/include")
[[ -s "$obj/niveaux.ok" && ! "$f/niveaux.py" -nt "$obj/niveaux.ok" ]] || { python3 "$f/niveaux.py" "$obj"; date > "$obj/niveaux.ok"; }
sources=("$f"/{Mac.mm,Menu.mm,Sortie.mm,Simulation.cpp,Niveaux.cpp,Partie.cpp,Portes.cpp,Son.cpp,Progression.cpp,Sauvegarde.mm}
    "$f/essai/PartieEssai.cpp" "$p"/Private/{RicocheyAutoPilotBrain,RicocheyGamepadControls,RicocheyModeCatalog}.cpp)
objets=(); lances=()
for s in "${sources[@]}"; do
    n="$(basename "$s")"; o="$obj/$n.o"; objets+=("$o")
    refaire=1
    if [[ -s "$o" && -s "$o.d" ]]; then
        refaire=0
        for d in $(sed -e 's/^[^:]*://' -e 's/\\$//' "$o.d" | tr -s ' \n' '\n' | sort -u); do
            [[ ! -e "$d" || "$d" -nt "$o" ]] && { refaire=1; break; }
        done
    fi
    [[ $refaire == 0 ]] && continue
    ( xcrun clang++ "${drapeaux[@]}" -MMD -MF "$o.d" -c "$s" -o "$o.tmp" && mv "$o.tmp" "$o" ) &
    lances+=($!)
    # Quatre compilations au plus : le Mac sert aussi à autre chose.
    if (( ${#lances[@]} >= 4 )); then wait "${lances[0]}"; lances=("${lances[@]:1}"); fi
done
for l in ${lances[@]+"${lances[@]}"}; do wait "$l"; done
xcrun clang++ -arch arm64 -mmacosx-version-min=15.0 "${objets[@]}" "$semis/libsemis.a" \
    -framework Cocoa -framework Metal -framework MetalKit -framework QuartzCore -framework AudioToolbox \
    -framework GameController -framework ImageIO -framework CoreText -framework Security -o "$app/MacOS/Ricochey Essai"
r="$app/Resources"
cp "$f/ressources/"{Ricochey.icns,Pont-R01.jpg} "$r/"
cp "$f/moteur/"{Jeu,Composition}.metal "$f/essai/Semis.metal" "$r/"
find "$heritage/ressources/Surfaces" -type f \( -name '*_BC.png' -o -name '*_N.png' \) -print0 |
while IFS= read -r -d '' image; do
    dest="$r/Surfaces/${image##*/}"
    [ -s "$dest" ] && [ ! "$image" -nt "$dest" ] || sips -Z 512 "$image" --out "$dest" >/dev/null
done
[[ -x "$obj/masques" ]] || xcrun clang++ -std=c++20 -O2 "$f/moteur/Masques.cpp" -lz -o "$obj/masques"
find "$heritage/ressources/Surfaces" -type f -name '*_ORME.png' -print0 |
while IFS= read -r -d '' image; do
    nom="${image##*/}"; dest="$r/Surfaces/${nom%.png}.rgba"
    [ -s "$dest" ] && [ ! "$image" -nt "$dest" ] || "$obj/masques" "$image" "$dest"
done
[[ -d "$r/Maillages" ]] || python3 "$f/moteur/maillages.py" "$heritage/ressources/Maillages" "$r/Maillages"
[[ -s "$r/Neons.rgba16f" ]] || python3 "$f/moteur/environnement.py" "$r/Neons.rgba16f"
cat > "$app/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Ricochey Essai</string>
<key>CFBundleIdentifier</key><string>fr.estrasse.ricochey.essai</string>
<key>CFBundleName</key><string>Ricochey Essai</string>
<key>CFBundleIconFile</key><string>Ricochey.icns</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.0.1</string>
<key>CFBundleVersion</key><string>1</string>
<key>LSApplicationCategoryType</key><string>public.app-category.action-games</string>
<key>GCSupportsGameMode</key><true/>
<key>LSSupportsGameMode</key><true/>
<key>LSMinimumSystemVersion</key><string>15.0</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
codesign --force --sign - "$bundle" 2>/dev/null
echo "$bundle"
