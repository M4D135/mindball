#!/usr/bin/env bash
# Construit et lance le banc « main humaine ». Rien d'autre que la simulation
# d'origine, la règle des trips et le pilote : ni image, ni son, ni fenêtre.
# Usage : bash essai/trip/humain/banc.sh <dossier-de-sortie> [options du banc]
set -euo pipefail
ici="$(cd "$(dirname "$0")" && pwd)"; f="$(cd "$ici/../../.." && pwd)"
out="${1:?Usage : banc.sh dossier-de-sortie [essai --vitesse 900 …]}"; shift
mkdir -p "$out"; out="$(cd "$out" && pwd)"
banc="$out/banc-humain"
if [[ -n "${SEMIS:-}" ]]; then
    lib="$SEMIS/libsemis.a"
else
    cargo build --lib --release --locked --offline --quiet --manifest-path "$f/essai/semis/Cargo.toml" --target-dir "$out/semis/target"
    lib="$out/semis/target/release/libsemis.a"
fi
refaire=0
for s in "$lib" "$ici/Banc.cpp" "$ici/PiloteHumain.hpp" "$ici/../Trip.hpp" "$f/Simulation.cpp" \
         "$f/heritage/moteur/Private/RicocheySimulation.cpp" "$f/heritage/moteur/Public/RicocheySimulation.h"; do
    [[ -x "$banc" && ! "$s" -nt "$banc" ]] || refaire=1
done
if [[ $refaire == 1 ]]; then
    xcrun clang++ -std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wno-unused-parameter -DRICOCHEY_ESSAI=1 \
        -I"$f" -I"$f/heritage/moteur/Public" "$ici/Banc.cpp" "$f/Simulation.cpp" "$lib" -framework Foundation -framework CoreGraphics -framework CoreText -framework ImageIO -framework AudioToolbox -o "$banc"
fi
exec "$banc" "$@"
