#!/usr/bin/env bash
# Compilation croisée x64 (llvm-mingw, rustup target add x86_64-pc-windows-gnu).
# Réutilise les octets préparés par la construction Mac, y compris les masques de réflexion.
set -euo pipefail
f="$(cd "$(dirname "$0")/.." && pwd -P)"
out="${1:?Usage : construire.sh nouveau-dossier chemin/Trip.app}"
app="${2:?Indiquer le paquet Mac du même jeu}"
if [[ -e "$out" ]]; then echo "Choisir un nouveau dossier de sortie." >&2; exit 1; fi
cxx="${CXX_WINDOWS:-x86_64-w64-mingw32-clang++}"
windres="${WINDRES_WINDOWS:-${cxx%clang++}windres}"
test -d "$app/Contents/Resources"
mkdir -p "$(dirname "$out")"
tmp=$(mktemp -d "$(dirname "$out")/.trip-build.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
tmp=$(cd "$tmp" && pwd -P)
bin="$tmp/Trip"; r="$bin/ressources"
mkdir -p "$r"
python3 "$f/windows/ressources.py" "$app" "$r" "$tmp/Version.h"
python3 "$f/windows/nuanceurs/convertir.py" "$r/HLSL"
(cd "$f/windows" && "$windres" -I . -I "$tmp" -i Trip.rc -o "$tmp/icone.o" -O coff)
python3 "$f/niveaux.py" "$tmp"
target=x86_64-pc-windows-gnu
cargo build --manifest-path "$f/essai/semis/Cargo.toml" --lib --locked --offline --release --target "$target" --target-dir "$tmp/semis"
p="$f/heritage/moteur"
"$cxx" -std=c++20 -O2 -ffp-contract=off -static -municode -UUNICODE -U_UNICODE -mwindows -pthread -Wl,-s -Wl,--stack,8388608 \
    -DRICOCHEY_ESSAI=1 -DRICOCHEY_TRIP=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_VOYAGE_DIRECT=1 \
    -I"$f" -I"$tmp" -I"$p/Public" -I"$f/essai/semis/include" \
    "$f/windows/"{Fenetre,Sortie,interface/Hud,rendu/Rendu}.cpp "$f/"{Simulation,Niveaux,Partie,Portes,Son,Progression,essai/PartieEssai}.cpp \
    "$p/Private/"{RicocheyAutoPilotBrain,RicocheyGamepadControls,RicocheyModeCatalog}.cpp \
    "$tmp/icone.o" "$tmp/semis/$target/release/libsemis.a" \
    -ld3d11 -ld3dcompiler -ldxgi -lwinmm -lshell32 -lole32 -lruntimeobject -lwindowscodecs -luuid -lgdi32 -lversion -ladvapi32 \
    -luserenv -lntdll -lws2_32 -lbcrypt -ldbghelp -lsynchronization -o "$bin/Trip.exe"
mv "$bin" "$out"
echo "$out/Trip.exe"
