#!/bin/bash
# Maillages et décors calculés de C1 : en-têtes d'origine Mac et Windows
# intacts contre ricochey::decors, bit à bit. S'exécute seul après env.sh.
# Quatre témoins : mac, livre (les maillages compilés dans Mac.mm lui-même),
# win, et winqa pour les parties de contrôle de l'arbre Windows.
# MAILLAGES_RUST juge un autre exécutable Rust ; GRAINES="54 7" change les
# tirages ; COUVERTURE=1 mesure la part de l'original exécutée ; GARDER=dossier
# conserve programmes et flux ; PC=dossier y prépare aussi les deux programmes
# Windows, à lancer et comparer sur un PC.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=${GARDER:-}
if [ -z "$dest" ]; then
    dest=$(mktemp -d "${TMPDIR:-/tmp}/maillages.XXXXXX")
    trap 'rm -rf "${dest:?}"' EXIT
fi
mkdir -p "$dest"
# Les compilations prennent leur tour dans la file de l'équipe, s'il y en a une.
tour=()
! command -v lourd >/dev/null || tour=(lourd)
rust="${MAILLAGES_RUST:-${CARGO_TARGET_DIR:-$ici/../target}/release/examples/maillages_c1}"
if [ -z "${MAILLAGES_RUST:-}" ]; then
    (cd "$ici/.." && ${tour[@]+"${tour[@]}"} cargo build -q --release --locked -p ricochey --example maillages_c1)
fi
mac="${TEMOIN_MAC:-${C1_MAC_TEMOIN:?}}/source/ferro"
win="${TEMOIN_WIN:-${C1_WIN_TEMOIN:?}}/source/ferro"
winqa=$win
# Mêmes drapeaux que construire.sh et windows/construire.sh pour C1.
drapeaux_mac=(-DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1)
drapeaux_win=(-DWINDOWS -DRICOCHEY_DEMO_REALISATION_WIN=1 -DRICOCHEY_VIRAGES_LOCAL=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1)
drapeaux_winqa=("${drapeaux_win[@]}" -DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0)
compiler() { # source, objet, options
    local source=$1 objet=$2
    shift 2
    ${tour[@]+"${tour[@]}"} ${CXX:-xcrun clang++} -std=c++20 -O2 -ffp-contract=off "$@" -c "$source" -o "$objet"
}
temoin() { # source/ferro, exécutable, options de compilation
    local f=$1 programme=$2 p="$1/heritage/moteur" pids=() unite
    shift 2
    mkdir -p "$programme.gen"
    python3 "$f/niveaux.py" "$programme.gen"
    sed -n '/^static std::vector<Sommet> cube(){/,/^}/p' "$f/Mac.mm" >"$programme.gen/Cube.inc"
    test "$(wc -l <"$programme.gen/Cube.inc")" -eq 10
    for unite in "$f"/{Simulation,Niveaux,Partie,Portes}.cpp "$p"/Private/RicocheyAutoPilotBrain.cpp "$ici/maillages-c1.cpp"; do
        compiler "$unite" "$programme.gen/$(basename "$unite").o" "$@" -I"$programme.gen" -I"$f" -I"$p/Public" &
        pids+=("$!")
    done
    for unite in "${pids[@]}"; do wait "$unite"; done
    ${CXX:-xcrun clang++} "$@" "$programme.gen"/*.o -o "$programme"
}
# Mac.mm compilé comme pour le client, main renommé, et lié au banc : aucun
# code de l'application ne s'exécute, seuls ses maillages servent. Les symboles
# inutiles au banc restent sans définition.
livre() {
    local g="$dest/mac.gen" l="$dest/livre.gen" p="$mac/heritage/moteur" o
    mkdir -p "$l"
    o=("${drapeaux_mac[@]}" -arch arm64 -mmacosx-version-min=15.0 -I"$mac" -I"$g" -I"$p/Public")
    compiler "$mac/Mac.mm" "$l/Mac.o" "${o[@]}" -Dmain=principal_mac -fobjc-arc & local a=$!
    compiler "$ici/maillages-c1.cpp" "$l/banc.o" "${o[@]}" -DLIVRE & local b=$!
    compiler "$p/Private/RicocheyUserSettings.cpp" "$l/reglages.o" "${o[@]}" & local c=$!
    wait $a; wait $b; wait $c
    xcrun clang++ -mmacosx-version-min=15.0 "$l"/{Mac,banc,reglages}.o "$g"/{Simulation,Niveaux,Partie,Portes,RicocheyAutoPilotBrain}.cpp.o \
        -Wl,-dead_strip,-undefined,dynamic_lookup -framework Cocoa -framework Metal -framework MetalKit \
        -framework QuartzCore -framework GameController -framework ImageIO -framework CoreText -o "$dest/livre"
}
if [ -z "${TEMOINS_PRETS:-}" ]; then
    temoin "$mac" "$dest/mac" "${drapeaux_mac[@]}"
    livre
    temoin "$win" "$dest/win" "${drapeaux_win[@]}"
    temoin "$win" "$dest/winqa" "${drapeaux_winqa[@]}"
fi
juger() { # témoin, hôte demandé au programme Rust
    "$dest/$1" "$graine" >"$dest/$1.flux" 2>"$dest/$1.txt"
    cmp "$dest/$2-rust.flux" "$dest/$1.flux" || { diff "$dest/$1.txt" "$dest/$2-rust.txt"; cat "$dest/$1.txt"; exit 1; }
    cmp "$dest/$2-rust.txt" "$dest/$1.txt"
    local octets
    octets=$(stat -f %z "$dest/$1.flux")
    test "$octets" -gt 60000000
    echo "RICOCHEY C1, maillages, graine $graine, témoin $1 : $(awk 'END{print $2}' "$dest/$1.txt") valeurs, $octets octets identiques"
}
for graine in ${GRAINES:-54 7 20261223}; do
    for hote in mac win winqa; do
        "$rust" "$hote" "$graine" >"$dest/$hote-rust.flux" 2>"$dest/$hote-rust.txt"
        juger "$hote" "$hote"
        [ "$hote" != mac ] || juger livre mac
    done
done
if [ "${COUVERTURE:-0}" = 1 ]; then
    for hote in mac winqa; do
        drapeaux="drapeaux_$hote[@]"
        temoin "${!hote}" "$dest/$hote-couverture" "${!drapeaux}" -fprofile-instr-generate -fcoverage-mapping
        LLVM_PROFILE_FILE="$dest/profil" "$dest/$hote-couverture" >/dev/null 2>&1
        xcrun llvm-profdata merge "$dest/profil" -o "$dest/profil.fusion"
        sources=()
        for t in NavetteR01 Serre GalerieVitree VitrailVortex CockpitMetal ObjetsBonus AtelierMagnetique ReliefParoi TranseConte PrismeFractal ArcadeFantome Maillages PoseSerre; do
            [ ! -e "${!hote}/$t.hpp" ] || sources+=("${!hote}/$t.hpp")
        done
        vu=("$dest/$hote-couverture" "-instr-profile=$dest/profil.fusion" "${sources[@]}")
        xcrun llvm-cov report "${vu[@]}" | tee "${SORTIES:-$dest}/maillages-couverture-$hote.txt"
        xcrun llvm-cov show "${vu[@]}" -show-branches=count >"${SORTIES:-$dest}/maillages-lignes-$hote.txt"
    done
fi
if [ -n "${PC:-}" ]; then
    mkdir -p "$PC"
    CXX="${CXX_WINDOWS:?}" temoin "$win" "$dest/pc.exe" "${drapeaux_win[@]}" -static
    (cd "$ici/.." && ${tour[@]+"${tour[@]}"} cargo build -q --release --locked --target x86_64-pc-windows-gnu -p ricochey --example maillages_c1)
    cp "$dest/pc.exe" "$PC/maillages-original.exe"
    cp "${CARGO_TARGET_DIR:-$ici/../target}/x86_64-pc-windows-gnu/release/examples/maillages_c1.exe" "$PC/maillages-rust.exe"
    printf 'maillages-original 54 >original.flux 2>original.txt\r\nmaillages-rust win 54 >rust.flux 2>rust.txt\r\nfc /b original.flux rust.flux\r\n' >"$PC/comparer.bat"
fi
