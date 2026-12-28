#!/usr/bin/env bash
# Construit l'application (son nom est dans Nom.hpp), à part du jeu : autre nom, autre identifiant,
# autre dossier de sauvegarde, sans mise à jour. Compilation par fichier.
set -euo pipefail
f="$(cd "$(dirname "$0")/../.." && pwd)"
out="${1:?Usage : construire.sh dossier-de-sortie}"
python3 -B "$f/windows/inventaire.py" >/dev/null
mkdir -p "$out/obj"; out="$(cd "$out" && pwd)"; obj="$out/obj"
# La bibliothèque Rust « semis », construite depuis ses sources (../semis, sans dépendance) ; SEMIS en désigne une déjà prête.
semis="${SEMIS:-}"
if [[ -z "$semis" ]]; then
    semis="$out/semis"; mkdir -p "$semis"
    MACOSX_DEPLOYMENT_TARGET=15.0 cargo build --release --offline --quiet --manifest-path "$f/essai/semis/Cargo.toml" --target-dir "$semis/target"
    ln -sfn "$f/essai/semis/include" "$semis/include"
    cmp -s "$semis/target/release/libsemis.a" "$semis/libsemis.a" || cp "$semis/target/release/libsemis.a" "$semis/libsemis.a"
fi
heritage="$f/heritage"; p="$heritage/moteur"
nom="$(sed -n 's/^#define TRIP_NOM "\(.*\)".*/\1/p' "$f/essai/trip/Nom.hpp")"; : "${nom:?}"
bundle="$out/$nom.app"; app="$bundle/Contents"
mkdir -p "$app"/{MacOS,Resources/Surfaces}
drapeaux=(-DRICOCHEY_ESSAI=1 -DRICOCHEY_TRIP=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_VOYAGE_DIRECT=1
    -arch arm64 -mmacosx-version-min=15.0 -Werror=unguarded-availability-new
    -std=c++20 -O2 -ffp-contract=off -fobjc-arc -I"$f" -I"$obj" -I"$p/Public" -I"$semis/include")
# Les fragments de règles peuvent changer sans modification de niveaux.py.
for source in "$f/niveaux.py" "$heritage/regles/"*.inc "$heritage/niveaux/"*.json; do
    if [[ ! -s "$obj/niveaux.ok" || "$source" -nt "$obj/niveaux.ok" ]]; then
        python3 "$f/niveaux.py" "$obj"
        date > "$obj/niveaux.ok"
        break
    fi
done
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
# Le commit, pour le journal de séance ; « modifié » si l'arbre n'est pas propre.
commit="$(git -C "$f" rev-parse --short=7 HEAD 2>/dev/null || echo inconnu)"
[[ "$commit" == inconnu || -z "$(git -C "$f" status --porcelain 2>/dev/null)" ]] || commit="$commit, modifié"
[[ -s "$obj/Version.o" && "$(cat "$obj/Version.commit" 2>/dev/null)" == "$commit" && ! "$f/essai/trip/Version.cpp" -nt "$obj/Version.o" ]] || {
    xcrun clang++ -arch arm64 -mmacosx-version-min=15.0 -std=c++20 -O2 -DTRIP_COMMIT="\"$commit\"" -c "$f/essai/trip/Version.cpp" -o "$obj/Version.o"
    printf '%s' "$commit" > "$obj/Version.commit"; }
objets+=("$obj/Version.o")
for l in ${lances[@]+"${lances[@]}"}; do wait "$l"; done
# -S : aucun chemin de l'ordinateur qui construit ne reste dans le programme.
# Écarter les fonctions et données de l’hôte Windows, en particulier le
# lettrage de pause. Le Mac utilise sa propre composition CoreText.
xcrun clang++ -arch arm64 -mmacosx-version-min=15.0 -Wl,-S,-dead_strip "${objets[@]}" "$semis/libsemis.a" \
    -framework Cocoa -framework Metal -framework MetalKit -framework QuartzCore -framework AudioToolbox \
    -framework GameController -framework ImageIO -framework CoreText -framework Security -o "$app/MacOS/$nom"
r="$app/Resources"
for ancien in "$r"/*.metal; do
    nomSource="${ancien##*/}"
    if [[ -f "$ancien" && ! -f "$f/essai/trip/$nomSource" && ! -f "$f/essai/trip/rencontres/$nomSource" &&
          ! -f "$f/moteur/$nomSource" && ! -f "$f/essai/$nomSource" ]]; then
        rm -f -- "$ancien"
    fi
done
python3 -B "$f/windows/inventaire.py" --ressources "$r" >/dev/null
cp "$f/ressources/"{Mindball.icns,Pont-R01.jpg} "$r/"
cp "$f/moteur/"{Jeu,Composition}.metal "$f/essai/Semis.metal" "$f/essai/trip/MENTIONS.txt" "$r/"
for m in "$f"/essai/trip/*.metal "$f"/essai/trip/rencontres/*.metal; do [ -e "$m" ] && cp "$m" "$r/"; done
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
<key>CFBundleExecutable</key><string>$nom</string>
<key>CFBundleIdentifier</key><string>fr.estrasse.mindball</string>
<key>CFBundleName</key><string>$nom</string>
<key>CFBundleIconFile</key><string>Mindball.icns</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.4.42</string>
<key>CFBundleVersion</key><string>67</string>
<key>LSApplicationCategoryType</key><string>public.app-category.action-games</string>
<key>GCSupportsGameMode</key><true/>
<key>LSSupportsGameMode</key><true/>
<key>LSMinimumSystemVersion</key><string>15.0</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
codesign --force --sign - "$bundle" 2>/dev/null
echo "$bundle"
