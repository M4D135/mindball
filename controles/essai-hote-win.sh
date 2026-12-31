#!/bin/bash
# Prépare, sur ce Mac, l'essai de l'application Windows à lancer sur un PC :
# l'application d'origine (windows/Fenetre.cpp intact, compilée par llvm-mingw)
# et l'application Rust, avec les mêmes ressources. Sur le PC, essai.cmd lance
# les essais --essai* des deux et compare leurs journaux et leurs images.
# Rien n'est exécuté ici : les programmes sont seulement compilés et liés.
# S'exécute seul après env.sh. Paramètre facultatif : dossier neuf du paquet.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=${1:-${SORTIES:?}/essai-hote-win}
[ ! -e "$dest" ] || { echo "Exiger un dossier neuf : $dest" >&2; exit 2; }
f="${C1_WIN_TEMOIN:?}/source/ferro"
mkdir -p "$dest"; dest="$(cd "$dest" && pwd)"
travail=$(mktemp -d "${TMPDIR:-/tmp}/essai-hote.XXXXXX")
trap 'rm -rf "${travail:?}"' EXIT
cible="${CARGO_TARGET_DIR:-$ici/../target}"
outils="${LLVM_MINGW:?}/bin"
# Icône et version de l'exécutable, celles du candidat C1.
(cd "$f/windows" && "$outils/x86_64-w64-mingw32-windres" -DRICOCHEY_CANDIDAT_VOYAGE=1 -I . -i Ricochey.rc -o "$travail/icone.o" -O coff)
(cd "$ici/.." && cargo build -q --release --locked -p ricochey --bin ressources)
(cd "$ici/.." && cargo rustc -q --release --locked --target x86_64-pc-windows-gnu -p ricochey-natif --bin ricochey-win -- -C link-arg="$travail/icone.o")
cp "$cible/x86_64-pc-windows-gnu/release/ricochey-win.exe" "$dest/Ricochey-rust.exe"
(cd "$ici/.." && cargo test -q --release --locked --target x86_64-pc-windows-gnu -p ricochey-natif --features essais --lib --no-run --message-format=json) |
    python3 -c 'import json,sys
for l in sys.stdin:
    m = json.loads(l)
    if m.get("executable"): print(m["executable"])' | tail -1 | while read -r t; do cp "$t" "$dest/tests-natif.exe"; done
python3 -B "$f/niveaux.py" "$travail/gen" >/dev/null
"${CXX_WINDOWS:?}" -std=c++20 -O2 -ffp-contract=off -static -municode -mwindows -pthread -w \
    -DRICOCHEY_DEMO_REALISATION_WIN=1 -DRICOCHEY_VIRAGES_LOCAL=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1 \
    -I"$f" -I"$travail/gen" -I"$f/tests" -I"$f/heritage/moteur/Public" \
    "$f/windows/"{Fenetre,Sortie}.cpp "$f/"{Simulation,Niveaux,Partie,Portes,Son}.cpp \
    "$f/heritage/moteur/Private/"{RicocheyAutoPilotBrain,RicocheyGamepadControls}.cpp "$travail/icone.o" \
    -ld3d11 -ld3dcompiler -ldxgi -lwinmm -lshell32 -lole32 -lwindowscodecs -luuid -lgdi32 -lgdiplus -lversion -ladvapi32 -lpsapi \
    -o "$dest/Ricochey-original.exe"
"$cible/release/ressources" windows "$f" "$dest/Ressources" "$dest/surfaces-preparees.log" >/dev/null
# L'original lit ses nuanceurs dans un fichier, Rust les embarque.
cp "$f/windows/Jeu.hlsl" "$dest/Ressources/"
# Les fonctions de fenêtre, de menu, de message et de manette appelées par
# l'original le sont toutes par Rust.
portes() {
    "$outils/llvm-readobj" --coff-imports "$1" | awk '/^ *Name: /{dll=tolower($2)} /Symbol:/{print dll, $2}' |
        grep -E '^(user32|gdi32|gdiplus|version|shell32|psapi|api-ms-win-core-psapi[^ ]*)\.dll' | awk '{print $2}' | sort -u
}
portes "$dest/Ricochey-original.exe" >"$travail/original"
portes "$dest/Ricochey-rust.exe" >"$travail/rust"
echo "Appelées par l'original seul : $(comm -23 "$travail/original" "$travail/rust" | tr '\n' ' ')"
echo "Appelées par Rust seul : $(comm -13 "$travail/original" "$travail/rust" | tr '\n' ' ')"
[ "$(wc -l <"$travail/original")" -gt 60 ]
# Aucune DLL à livrer avec l'exécutable.
"$outils/llvm-readobj" --coff-imports "$dest/Ricochey-rust.exe" | awk '/^ *Name: /{print tolower($2)}' | sort -u >"$travail/dll"
! grep -E 'libunwind|libc\+\+|libgcc|winpthread' "$travail/dll"
cp "$ici/essai-hote-win.cmd" "$dest/essai.cmd"
cp "$ici/essai-hote-win.txt" "$dest/LISEZ-MOI.txt"
(cd "$dest" && find . -type f ! -name SHA256.txt | sort | xargs shasum -a 256 >SHA256.txt)
echo "Essai prêt, non exécuté : $dest ($(du -sh "$dest" | cut -f1))"
