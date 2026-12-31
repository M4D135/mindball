#!/bin/bash
# Construit un dossier prêt à lancer, entièrement en Rust, sans aucun C++.
# Usage : construire-rico.sh mac|windows FERRO SORTIE
# FERRO est le dossier source/ferro de l'original. SORTIE doit être neuf :
# la préparation se fait sous un autre nom et ne devient SORTIE qu'à la fin.
set -euo pipefail
ici="$(cd "$(dirname "$0")" && pwd)"
plateforme="${1:?Usage : construire-rico.sh mac|windows FERRO SORTIE}"
ferro="${2:?Usage : construire-rico.sh mac|windows FERRO SORTIE}"
sortie="${3:?Usage : construire-rico.sh mac|windows FERRO SORTIE}"
[ $# -eq 3 ] || { echo "Usage : construire-rico.sh mac|windows FERRO SORTIE" >&2; exit 2; }
[ -d "$ferro" ] || { echo "FERRO illisible : $ferro" >&2; exit 2; }
[ ! -e "$sortie" ] || { echo "Exiger une SORTIE neuve : $sortie" >&2; exit 2; }
case "$plateforme" in mac|windows) ;; *) echo "Plateforme inconnue : $plateforme" >&2; exit 2 ;; esac
ferro="$(cd "$ferro" && pwd)"
mkdir -p "$(dirname "$sortie")"
# À côté de SORTIE : sur le même volume, le renommage final est d'un seul bloc.
travail="$(mktemp -d "$(dirname "$sortie")/.construire-rico.XXXXXX")"
chmod 755 "$travail"
journaux="$(mktemp -d "${TMPDIR:-/tmp}/construire-rico-journaux.XXXXXX")"
trap 'rm -rf -- "$travail" "$journaux"' EXIT
cible="${CARGO_TARGET_DIR:?charger env.sh}"

verifier_windows() {
    local exe="$1" readobj
    readobj="${LLVM_MINGW:-}/bin/llvm-readobj"
    [ -x "$readobj" ] || readobj="$(command -v llvm-readobj || true)"
    [ -n "$readobj" ] && [ -x "$readobj" ] || { echo "llvm-readobj introuvable" >&2; exit 1; }
    "$readobj" --file-headers "$exe" | grep -q "Machine: IMAGE_FILE_MACHINE_AMD64" || { echo "Windows : architecture x64 absente" >&2; exit 1; }
    "$readobj" --file-headers "$exe" | grep -q "Subsystem: IMAGE_SUBSYSTEM_WINDOWS_GUI" || { echo "Windows : sous-système graphique absent" >&2; exit 1; }
    local ressources
    ressources="$("$readobj" --coff-resources "$exe")" || { echo "Windows : ressources illisibles" >&2; exit 1; }
    grep -q "Type: ICON" <<<"$ressources" || { echo "Windows : icône absente" >&2; exit 1; }
    grep -q "Type: GROUP_ICON" <<<"$ressources" || { echo "Windows : groupe d'icônes absent" >&2; exit 1; }
    grep -q "Type: VERSIONINFO" <<<"$ressources" || { echo "Windows : version absente" >&2; exit 1; }
    python3 - "$readobj" "$exe" <<'PY' || { echo "Windows : version numérique 0.1.9.54 absente" >&2; exit 1; }
import struct, subprocess, sys
sortie = subprocess.run([sys.argv[1], '--coff-resources', sys.argv[2]], check=True, capture_output=True, text=True).stdout
lignes = sortie.splitlines()
for i, ligne in enumerate(lignes):
    if 'Type: VERSIONINFO' not in ligne:
        continue
    octets = bytearray()
    for suivante in lignes[i:]:
        if 'Data (' in suivante:
            continue
        if suivante.strip() == ')':
            break
        for groupe in suivante.split(':', 1)[-1].split('|')[0].split():
            if len(groupe) == 8 and all(c in '0123456789ABCDEF' for c in groupe):
                octets.extend(bytes.fromhex(groupe))
    idx = octets.find(b'\xbd\x04\xef\xfe')
    if idx < 0 or len(octets) < idx + 24:
        sys.exit(1)
    ms, ls, pms, pls = struct.unpack_from('<IIII', octets, idx + 8)
    sys.exit(0 if (ms >> 16, ms & 0xFFFF, ls >> 16, ls & 0xFFFF) == (0, 1, 9, 54)
             and (pms >> 16, pms & 0xFFFF, pls >> 16, pls & 0xFFFF) == (0, 1, 9, 54) else 1)
sys.exit(1)
PY
    # La version et la description sont en UTF-16LE dans les ressources.
    python3 - "$exe" <<'PY' || { echo "Windows : version 0.1.9.54 ou description Voyage C1 absente" >&2; exit 1; }
import sys
data = open(sys.argv[1], 'rb').read()
sys.exit(0 if '0.1.9.54'.encode('utf-16le') in data and 'Ricochey Voyage C1'.encode('utf-16le') in data else 1)
PY
    "$readobj" --coff-imports "$exe" | awk '/^ *Name: /{print tolower($2)}' | sort -u >"$journaux/dll"
    if grep -E 'libunwind|libc\+\+|libgcc|winpthread' "$journaux/dll"; then
        echo "Windows : bibliothèque à livrer détectée" >&2; exit 1
    fi
}

materiaux="bamboo_slats brushed_steel carbon_fiber ceramic_pearl chrome_panels copper_patina glazed_brick gold_foil gold_plaster led_tiles molten_gold mosaic_glass neon_liquid oak_planks obsidian_mirror riveted_steel rusted_steel stained_glass walnut_planks wet_concrete"
attendus_surfaces_png() { for m in $materiaux; do printf 'T_%s_BC.png\nT_%s_N.png\n' "$m" "$m"; done; }
attendus_surfaces_mac() { for m in $materiaux; do printf 'T_%s_BC.png\nT_%s_N.png\nT_%s_ORME.rgba\n' "$m" "$m" "$m"; done; }
attendus_maillages() { printf '%s\n' Ball Cylinder Cone Pyramid Brick MagnetBody MagnetTips Bumper PickupLife PickupShield PickupX2 PickupGeneric | sed 's/$/.sommets/'; }
verifier_noms() { # dossier, quoi, noms attendus… (même mécanique que emballer-c1.py)
    local dossier="$1" quoi="$2"; shift 2
    [ -d "$dossier" ] || { echo "$quoi : dossier absent" >&2; exit 1; }
    [ -z "$(find "$dossier" -mindepth 1 -type d -print -quit)" ] || { echo "$quoi : sous-dossier inattendu" >&2; exit 1; }
    if ! diff <(printf '%s\n' "$@" | sort) <(find "$dossier" -maxdepth 1 -type f -exec basename {} + | sort) >/dev/null; then
        echo "$quoi : noms inattendus" >&2; exit 1
    fi
    [ -z "$(find "$dossier" -maxdepth 1 -type f -size 0 -print -quit)" ] || { echo "$quoi : fichier vide" >&2; exit 1; }
}

case "$plateforme" in
mac)
    (cd "$ici/.." && lourd cargo build --release --locked -q -p ricochey-natif --bin ricochey-mac)
    (cd "$ici/.." && lourd cargo build --release --locked -q -p ricochey --bin ressources)
    app="$travail/Ricochey.app/Contents"
    mkdir -p "$app/MacOS" "$app/Resources"
    cp "$cible/release/ricochey-mac" "$app/MacOS/Ricochey"
    "$cible/release/ressources" mac "$ferro" "$app/Resources" >"$journaux/ressources.log"
    verifier_noms "$app/Resources/Surfaces" "Mac : Surfaces" $(attendus_surfaces_mac)
    verifier_noms "$app/Resources/Maillages" "Mac : Maillages" $(attendus_maillages)
    # Même gabarit et mêmes remplacements plutil que l'original en Voyage C1 :
    # plutil trie les clés et reformate le fichier, d'où l'égalité octet pour octet.
    cat >"$app/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Ricochey</string>
<key>CFBundleIdentifier</key><string>fr.estrasse.ricochey.ferro</string>
<key>CFBundleName</key><string>Ricochey</string>
<key>CFBundleIconFile</key><string>Ricochey.icns</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.1.9</string>
<key>CFBundleVersion</key><string>54</string>
<key>LSApplicationCategoryType</key><string>public.app-category.games</string>
<key>LSMinimumSystemVersion</key><string>15.0</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
    plutil -replace CFBundleIdentifier -string fr.estrasse.ricochey.voyage.c1 "$app/Info.plist"
    plutil -replace CFBundleName -string "Ricochey Voyage C1" "$app/Info.plist"
    [ "$(xcrun vtool -show-build "$app/MacOS/Ricochey" | awk '$1=="minos" {print $2; exit}')" = "15.0" ] || { echo "Mac : version minimale de macOS inattendue" >&2; exit 1; }
    lipo "$app/MacOS/Ricochey" -verify_arch arm64
    if find "$travail/Ricochey.app" -name '*.metal' | grep -q .; then echo "Mac : .metal inattendu" >&2; exit 1; fi
    codesign --force --sign - "$travail/Ricochey.app" 2>/dev/null
    codesign --verify --strict --deep "$travail/Ricochey.app"
    ;;
windows)
    export RICOCHEY_RESSOURCES="${RICOCHEY_RESSOURCES:-$ferro/ressources}"
    (cd "$ici/.." && lourd cargo build --release --locked --target x86_64-pc-windows-gnu -q -p ricochey-natif --bin ricochey-win)
    (cd "$ici/.." && lourd cargo build --release --locked -q -p ricochey --bin ressources)
    mkdir -p "$travail/Ressources"
    cp "$cible/x86_64-pc-windows-gnu/release/ricochey-win.exe" "$travail/Ricochey.exe"
    "$cible/release/ressources" windows "$ferro" "$travail/Ressources" "$journaux/recu.log" >"$journaux/ressources.log"
    verifier_noms "$travail/Ressources/Surfaces" "Windows : Surfaces" $(attendus_surfaces_png)
    verifier_noms "$travail/Ressources/Maillages" "Windows : Maillages" $(attendus_maillages)
    [ ! -e "$travail/Ressources/Jeu.hlsl" ] || { echo "Windows : Jeu.hlsl inattendu" >&2; exit 1; }
    [ -z "$(find "$travail" -maxdepth 1 -iname '*.dll' -print -quit)" ] || { echo "Windows : DLL inattendue" >&2; exit 1; }
    verifier_windows "$travail/Ricochey.exe"
    ;;
esac

# La préparation est complète et vérifiée : elle devient la sortie.
if [ -e "$sortie" ]; then echo "Exiger une SORTIE neuve : $sortie" >&2; exit 2; fi
mv "$travail" "$sortie"
echo "$plateforme : $sortie"
