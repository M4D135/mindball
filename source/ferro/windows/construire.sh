#!/usr/bin/env bash
# Production locale sur Mac/Linux via llvm-mingw, aucun paquet à installer.
set -euo pipefail
f="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
out="${1:?Usage : construire.sh NOUVEAU_DOSSIER}"
if [[ -e "$out/Ricochey.exe" ]]; then
    echo "La sortie existe déjà, choisir un nouveau dossier." >&2; exit 1
fi
mkdir -p "$out/Ressources"
out="$(cd -- "$out" && pwd -P)"
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
p="$f/heritage/moteur"
cxx="${CXX_WINDOWS:-x86_64-w64-mingw32-clang++}"
windres="${WINDRES_WINDOWS:-${cxx%clang++}windres}"
test -s "$f/ressources/Ricochey.ico"
(cd "$f/windows" && "$windres" -I . -i Ricochey.rc -o "$tmp/icone.o" -O coff)
python3 "$f/niveaux.py" "$tmp"
python3 "$f/windows/ressources.py" "$out/Ressources"
cp "$f/windows/Jeu.hlsl" "$out/Ressources/"
"$cxx" -std=c++20 -O2 -ffp-contract=off -static -municode -mwindows -pthread -DRICOCHEY_DEMO_REALISATION_WIN=1 \
    -I"$f" -I"$tmp" -I"$p/Public" \
    "$f/windows/"{Fenetre,Sortie}.cpp "$f/"{Simulation,Niveaux,Partie,Portes,Son}.cpp \
    "$p/Private/"{RicocheyAutoPilotBrain,RicocheyGamepadControls}.cpp "$tmp/icone.o" \
    -ld3d11 -ld3dcompiler -ldxgi -lwinmm -lshell32 -lole32 -lwindowscodecs -luuid -lgdi32 -lgdiplus -lversion -ladvapi32 \
    -o "$out/Ricochey.exe"
