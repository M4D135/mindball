#!/bin/bash
# Paramètres : source/ferro du témoin C1, source/ferro du candidat, dossier temporaire.
set -eu
dest=$3
mkdir -p "$dest"
banc="$(cd "$(dirname "$0")" && pwd)/bruitages-c1.cpp"
libs=("${FERRO_RUST_LIB:?}/libricochey.a" "@$(cd "$(dirname "$0")" && pwd)/liens-mac.rsp")
for version in original rust; do
    if [ $version = original ]; then f=$1; lier=(); else f=$2; lier=("${libs[@]}"); fi
    p="$f/heritage/moteur/Private"
    (xcrun clang++ -std=c++20 -O2 -ffp-contract=off -I"$f" -I"$f/heritage/moteur/Public" "$banc" \
        "$p"/{RicocheyImpactAudio,RicocheySynthMusic,RicocheySurfaceCatalog,RicocheyUserSettings}.cpp \
        ${lier[@]+"${lier[@]}"} -o "$dest/bruitages-$version"
    "$dest/bruitages-$version" >"$dest/bruitages-$version.pcm") &
done
wait
cmp "$dest/bruitages-original.pcm" "$dest/bruitages-rust.pcm"
octets=$(stat -f %z "$dest/bruitages-original.pcm")
test "$octets" -gt 50000000
echo "RICOCHEY C1, bruitages : 4000 sons et 20000 acoustiques, $octets octets identiques"
rm "$dest"/bruitages-{original,rust}.pcm
