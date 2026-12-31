#!/bin/bash
# Fonctions de Windows de l'accueil et du tableau de bord : celles que
# l'original compilé par MinGW appelle vraiment, celles du faux GDI du banc et
# celles de ricochey-natif/src/menu_win/gdi_win.rs doivent être les mêmes.
# Vérifie aussi les déclarations du faux GDI contre les en-têtes de MinGW.
# Appelé par comparer-cockpit-win.sh avec IMPORTS=1 ; ne lance rien de Windows.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=${1:?dossier temporaire}
f="${C1_WIN_TEMOIN:?}/source/ferro"
xcrun clang++ -std=c++20 -I"$ici/faux-gdi" -fsyntax-only "$ici/abi-gdi.cpp"
if [ ! -x "${CXX_WINDOWS:-}" ]; then echo "MinGW absent : appels de l'original non comparés"; exit 1; fi
"$CXX_WINDOWS" -std=c++20 -fsyntax-only "$ici/abi-gdi.cpp"
echo "En-têtes GDI et GDI+ : faux et MinGW concordent"
[ -d "$dest/gen" ] || python3 -B "$f/niveaux.py" "$dest/gen" >/dev/null
"$CXX_WINDOWS" -std=c++20 -O2 -ffp-contract=off -w -DRICOCHEY_DEMO_REALISATION_WIN=1 -DRICOCHEY_VIRAGES_LOCAL=1 \
    -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1 -I"$dest/gen" -I"$f" -I"$f/heritage/moteur/Public" \
    -c "$ici/cockpit-win-appels.cpp" -o "$dest/appels.o"
"${LLVM_MINGW:?}/bin/llvm-nm" -u "$dest/appels.o" | awk '{print $2}' |
    sed -n 's/^__imp_//p; /^Gdip/p' | sort -u >"$dest/original"
# Dans l'objet mais jamais sur ces chemins : la mémoire de l'objet C++ Image
# (GdiplusBase) et sa copie virtuelle, sans équivalent dans le portage.
printf '%s\n' GdipAlloc GdipCloneImage GdipFree >"$dest/hors-chemin"
grep -vxFf "$dest/hors-chemin" "$dest/original" >"$dest/appeles"
[ "$(wc -l <"$dest/appeles")" -eq $(($(wc -l <"$dest/original") - 3)) ]
# Le faux GDI définit en plus la surcharge réelle de FillRectangle, que
# l'accueil ne choisit pas.
grep -ohE '^inline [A-Za-z_:* ]*[ *]([A-Z][A-Za-z0-9]*|lstrlenW)\(' "$ici"/faux-gdi/*.h |
    sed -E 's/\($//; s/.*[ *]//' | grep -vx GdipFillRectangle | sort -u >"$dest/faux"
diff "$dest/appeles" "$dest/faux"
# Chaque fonction a son appel dans la mise en œuvre Windows du trait, sauf
# lstrlenW : le portage compte lui-même jusqu'au zéro (gdi::jusqu_au_zero).
rust="$ici/../ricochey-natif/src/menu_win/gdi_win.rs"
grep -vx lstrlenW "$dest/appeles" >"$dest/dessin"
while read -r nom; do
    grep -qE "(w|plus)::$nom\(|fn $nom\(" "$rust" || { echo "$nom absent de gdi_win.rs"; exit 1; }
done <"$dest/dessin"
[ "$(grep -oE '(w|plus)::[A-Z][A-Za-z0-9]*\(|fn [A-Z][A-Za-z0-9]*\(' "$rust" | sed -E 's/.*(::|fn )//; s/\($//' |
    grep -vxE 'HDC|HGDIOBJ|HBRUSH|HRGN|DIB_USAGE|GET_STOCK_OBJECT_FLAGS|PEN_STYLE|BACKGROUND_MODE|CREATE_POLYGON_RGN_MODE|WrapMode|InterpolationMode|PixelOffsetMode|FillMode|CombineMode' |
    sort -u | diff - "$dest/dessin" | wc -l)" -eq 0 ]
echo "Appels de Windows : $(wc -l <"$dest/dessin" | tr -d ' ') fonctions de GDI et de GDI+, les mêmes dans l'original compilé par MinGW, le faux GDI et gdi_win.rs"
# LIEN=1 : les essais de gdi_win.rs sont liés pour Windows, sans être lancés, et
# l'exécutable doit importer chacune de ces fonctions. Prouve que la mise en
# œuvre se lie contre les bibliothèques de MinGW, pas qu'elle dessine juste.
if [ "${LIEN:-0}" = 1 ]; then
    (cd "$ici/.." && cargo test -q --no-run --release --locked -p ricochey-natif --lib --target x86_64-pc-windows-gnu 2>"$dest/lien.journal") ||
        { cat "$dest/lien.journal"; exit 1; }
    exe=$(ls -t "${CARGO_TARGET_DIR:-$ici/../target}"/x86_64-pc-windows-gnu/release/deps/ricochey_natif-*.exe | head -1)
    "$LLVM_MINGW/bin/llvm-readobj" --coff-imports "$exe" | awk '/Symbol:/{print $2}' | sort -u >"$dest/importes"
    manque=$(comm -23 "$dest/dessin" "$dest/importes")
    [ -z "$manque" ] || { echo "Absents de l'exécutable Windows : $manque"; exit 1; }
    echo "Lien Windows : l'exécutable des essais importe ces $(wc -l <"$dest/dessin" | tr -d ' ') fonctions ; il n'a pas été lancé"
fi
