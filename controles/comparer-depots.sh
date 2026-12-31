#!/bin/bash
# Paramètres : source/ferro du témoin C1 Mac, celui du témoin C1 Windows,
# dossier temporaire. Sauvegardes des deux clients : retours, appels système et
# octets de tous les fichiers. Le code Windows d'origine se compile tel quel sur
# un système Win32 d'essai (win32-essai), Rust appelle le même.
set -eu
mac=$1
win=$2
dest=$3
mkdir -p "$dest"
ici="$(cd "$(dirname "$0")" && pwd)"
cargo build --release --offline --locked --manifest-path "$ici/../Cargo.toml" -p ricochey --example depots_mac_c1 --example depots_win_c1
rust="${CARGO_TARGET_DIR:-$ici/../target}/release/examples/libdepots"
libs=(-DRUST -framework Metal -framework IOKit -framework CoreFoundation -framework GameController -framework Security)
flags=(-arch arm64 -mmacosx-version-min=15.0 -std=c++20 -O2 -ffp-contract=off -DRICOCHEY_CANDIDAT_VOYAGE=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0)
if [ -n "${GRAINE:-}" ]; then flags+=("-DGRAINE=${GRAINE}ull"); fi
if [ -n "${COUVERTURE:-}" ]; then flags+=(-fprofile-instr-generate -fcoverage-mapping); fi
# Le réglage de la croisière vient de la fenêtre, dont le reste demande Windows.
sed -n '/^    bool croisiere=false;/,/^    bool pause=false/p' "$win/windows/Fenetre.cpp" | sed '$d' >"$dest/croisiere.inc"
grep -q sauverCroisiere "$dest/croisiere.inc"

essayer() { # nom, version, sources et options
    nom=$1 version=$2; shift 2
    # Noms de même longueur : la taille des liens symboliques est comparée.
    d=$(mktemp -d "$dest/essai-${version:0:1}.XXXXXX")
    xcrun clang++ "${flags[@]}" "$@" -framework Foundation -framework Cocoa -o "$dest/$nom-$version"
    LLVM_PROFILE_FILE="$dest/$nom-$version.profraw" "$dest/$nom-$version" "$d" >"$dest/$nom-$version.bin" 2>"$dest/$nom-$version.txt"
    rmdir "$d"
}
comparer() { # nom, titre
    cmp "$dest/$1-original.bin" "$dest/$1-rust.bin"
    octets=$(stat -f %z "$dest/$1-original.bin")
    test "$octets" -gt 1000000
    echo "RICOCHEY C1, sauvegardes $2 : $(cat "$dest/$1-original.txt") opérations, $octets octets identiques"
    rm "${dest:?}/${1:?}-original.bin" "${dest:?}/${1:?}-rust.bin"
}
# L'original se lie sans aucune bibliothèque Rust.
taches=()
m=(-fobjc-arc "-DCALCULS=${CALCULS:-60000}" "-DPARTIES=${PARTIES:-900}" -I"$mac" -I"$mac/heritage/moteur/Public" -I"$mac/heritage/regles" "$ici/depots-c1.mm")
essayer mac original "${m[@]}" "$mac"/{Sauvegarde.mm,Progression.cpp} "$mac/heritage/moteur/Private/RicocheyUserSettings.cpp" & taches+=($!)
essayer mac rust "${m[@]}" "${rust}_mac_c1.a" "${libs[@]}" & taches+=($!)
w=("-DPARTIES=${PARTIES:-900}" -I"$ici/win32-essai" -I"$win" -I"$dest" "$ici/depots-windows-c1.cpp")
essayer win original "${w[@]}" & taches+=($!)
essayer win rust "${w[@]}" "${rust}_win_c1.a" "${libs[@]}" & taches+=($!)
for t in "${taches[@]}"; do wait "$t"; done
comparer mac Mac
comparer win Windows
