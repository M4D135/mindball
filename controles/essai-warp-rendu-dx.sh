#!/bin/bash
# Prépare, sur ce Mac, l'essai du moteur Direct3D à lancer sur un PC Windows :
# le moteur d'origine (windows/Direct3D.hpp intact, compilé par llvm-mingw) et
# le moteur Rust rendent les mêmes scènes avec WARP, le rendu logiciel de
# Windows, et relisent leurs images. Sur le PC, essai.cmd compare les deux.
# Rien n'est exécuté ici : les deux programmes sont seulement compilés et liés.
# S'exécute seul après env.sh. Paramètre facultatif : dossier neuf du paquet.
# SURFACES=origine copie les textures de 4096 points (152 Mo) au lieu des
# surfaces préparées de C1 : WIC les réduit alors au chargement.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=${1:-${SORTIES:?}/essai-warp-rendu-dx}
[ ! -e "$dest" ] || { echo "Exiger un dossier neuf : $dest" >&2; exit 2; }
f="${C1_WIN_TEMOIN:?}/source/ferro"
mkdir -p "$dest"; dest="$(cd "$dest" && pwd)"
travail=$(mktemp -d "${TMPDIR:-/tmp}/essai-warp.XXXXXX")
trap 'rm -rf "${travail:?}"' EXIT
cible="${CARGO_TARGET_DIR:-$ici/../target}"
(cd "$ici/.." && cargo build -q --release --locked -p ricochey --bin ressources)
(cd "$ici/.." && cargo build -q --release --locked --target x86_64-pc-windows-gnu -p ricochey-natif --features essais \
    --example rendu_dx_c1)
cp "$cible/x86_64-pc-windows-gnu/release/examples/rendu_dx_c1.exe" "$dest/"
python3 -B "$ici/rendu-dx-identite.py" "$f/windows/RenduVirages.hpp" "$travail/rendu-dx-identite.hpp"
python3 -B "$f/niveaux.py" "$travail/gen" >/dev/null
# Les drapeaux du client Windows de C1, et les vrais en-têtes de Windows.
"${CXX_WINDOWS:?}" -std=c++20 -O2 -ffp-contract=off -static -fno-access-control -w -DESSAI_WINDOWS \
    -DRICOCHEY_DEMO_REALISATION_WIN=1 -DRICOCHEY_VIRAGES_LOCAL=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1 \
    -I"$travail" -I"$travail/gen" -I"$f" -I"$f/heritage/moteur/Public" "$ici/rendu-dx-c1.cpp" \
    "$f"/{Partie,Simulation,Niveaux,Portes}.cpp "$f/heritage/moteur/Private"/{RicocheyAutoPilotBrain,RicocheySurfaceCatalog}.cpp \
    -ld3d11 -ld3dcompiler -ldxgi -lole32 -lwindowscodecs -luuid -lgdi32 -o "$dest/temoin.exe"
# Ressources du paquet C1 ; le moteur d'origine lit en plus son Jeu.hlsl.
if [ "${SURFACES:-preparees}" = origine ]; then
    "$cible/release/ressources" windows "$f" "$dest/Ressources" >/dev/null
else
    "$cible/release/ressources" windows "$f" "$dest/Ressources" "$dest/surfaces-preparees.log" >/dev/null
fi
cp "$f/windows/Jeu.hlsl" "$dest/Ressources/"
# Les deux programmes entrent dans Windows par les mêmes portes, à la
# compilation des nuanceurs près : fichier pour l'un, texte embarqué pour l'autre.
portes() {
    "${LLVM_MINGW:?}/bin/llvm-readobj" --coff-imports "$1" | awk '/Symbol:/{print $2}' |
        grep -xE 'D3D11CreateDevice|D3D11CreateDeviceAndSwapChain|D3DCompile(FromFile)?|CoInitializeEx|CoUninitialize|CoCreateInstance|CreateWindowExW' |
        sed 's/^D3DCompileFromFile$/D3DCompile/' | sort -u
}
portes "$dest/temoin.exe" >"$travail/original"
portes "$dest/rendu_dx_c1.exe" >"$travail/rust"
diff "$travail/original" "$travail/rust"
[ "$(wc -l <"$travail/rust")" -eq 7 ]
cp "$ici/essai-warp-rendu-dx.cmd" "$dest/essai.cmd"
cp "$ici/essai-warp-rendu-dx.txt" "$dest/LISEZ-MOI.txt"
(cd "$dest" && find . -type f ! -name SHA256.txt | sort | xargs shasum -a 256 >SHA256.txt)
echo "Essai WARP prêt, non exécuté : $dest ($(du -sh "$dest" | cut -f1))"
