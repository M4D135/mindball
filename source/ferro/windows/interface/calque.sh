#!/usr/bin/env bash
# Régénérer sur Mac après une modification du fond dans Menu.mm.
set -euo pipefail
f="$(cd "$(dirname "$0")/../.." && pwd -P)"
out="${1:?Indiquer la construction de Mindball sur Mac}"
out="$(cd "$out" && pwd -P)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
xcrun clang++ -arch arm64 -mmacosx-version-min=15.0 -std=c++20 -ffp-contract=off -fobjc-arc -O2 \
  -DRICOCHEY_ESSAI=1 -DRICOCHEY_TRIP=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_VOYAGE_DIRECT=1 -DTRIP_CALQUE_COCKPIT=1 \
  -I"$f" -I"$out/obj" -I"$f/heritage/moteur/Public" -I"$f/essai/semis/include" \
  -c "$f/Menu.mm" -o "$tmp/menu.o"
MACOSX_DEPLOYMENT_TARGET=15.0 rustc --edition 2024 -O "$f/windows/interface/calque.rs" \
  -C link-arg="$tmp/menu.o" -C link-arg=-Wl,-dead_strip -l c++ -l framework=Cocoa -l framework=CoreText -l framework=CoreGraphics \
  -o "$tmp/calque"
"$tmp/calque" "${2:?Indiquer le fichier à produire}"
