#!/usr/bin/env bash
# À lancer sur Mac après construire.sh du jeu Mac. Réutilise les objets
# de cette même construction pour tester le code de l'hôte sans fenêtre.
set -euo pipefail
f="$(cd "$(dirname "$0")/.." && pwd -P)"
out="${1:?Indiquer le dossier de construction Mac contenant obj et semis}"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
p="$f/heritage/moteur"
compiler_essai_trip() {
    xcrun clang++ -arch arm64 -mmacosx-version-min=15.0 -std=c++20 -ffp-contract=off -O2 \
    -DRICOCHEY_ESSAI=1 -DRICOCHEY_TRIP=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_VOYAGE_DIRECT=1 \
    -I"$f" -I"$out/obj" -I"$p/Public" -I"$f/essai/semis/include" \
    "$@" "$out/obj/"{Simulation,Niveaux,Partie,Portes,Son,Progression,PartieEssai,RicocheyAutoPilotBrain,RicocheyGamepadControls,RicocheyModeCatalog}.cpp.o \
    "$out/semis/libsemis.a" -framework Security -framework CoreFoundation -framework Foundation -framework CoreGraphics -framework CoreText -framework ImageIO -framework AudioToolbox
}
if [[ "${2:-}" = --imprimer-pause || "${2:-}" = --imprimer-aventure ]]; then
    compiler_essai_trip -DTRIP_IMPRIMER_LIBELLES=1 "$f/windows/interface/"{Hud,Imprimer}.cpp \
        -framework Cocoa -framework CoreText -framework CoreGraphics -o "$tmp/imprimer"
    CFFIXED_USER_HOME="$tmp" "$tmp/imprimer" "$tmp/textes" "$2"
    cargo run --quiet --locked --offline --release --manifest-path "$f/../../ferro-rust/arcade/Cargo.toml" \
        --features quartz --example imprimer -- "$tmp/textes" "${3:?Indiquer le fichier à produire}"
    exit
fi
compiler_essai_trip "$f/windows/Essai.cpp" -o "$tmp/essai"
compiler_essai_trip -DTRIP_REFERENCE_MAC=1 "$f/windows/interface/"{Hud,Tests}.cpp -fobjc-arc "$f/Menu.mm" \
    -framework Cocoa -framework CoreText -framework CoreGraphics -o "$tmp/interface"
poses=$(python3 -B -c 'import runpy,sys; print(",".join(runpy.run_path(sys.argv[1])["POSES"]))' "$f/windows/parite.py")
for variable in ${!TRIP_@}; do unset "$variable"; done
"$tmp/essai" "$tmp/profil" "$poses"
"$tmp/interface"
