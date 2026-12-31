#!/bin/bash
set -eu
dossier=${1:?Dossier temporaire}
ref=${2:?Dépôt original}
port=${3:?Dépôt traduit}
temoin="$(cd "$(dirname "$0")" && pwd)/raquette-c1.cpp"
mkdir -p "$dossier"
for version in original rust;do
  racine="$ref"
  lier=()
  if [ "$version" = rust ]; then
    racine="$port"
    lier=("$FERRO_RUST_LIB/libricochey.a" "@$(cd "$(dirname "$0")" && pwd)/liens-mac.rsp")
  fi
  f="$racine/source/ferro"
  python3 "$f/niveaux.py" "$dossier/gen-$version"
  xcrun clang++ -I"$dossier/gen-$version" "$f/Niveaux.cpp" -std=c++20 -ffp-contract=off -O2 -I"$f" -I"$f/heritage/moteur/Public" \
      "$f/Simulation.cpp" "$f/heritage/moteur/Private/RicocheyModeCatalog.cpp" "$temoin" \
      ${lier[@]+"${lier[@]}"} -o "$dossier/raquette-$version"
  "$dossier/raquette-$version" >"$dossier/raquette-$version.f64"
done
cmp "$dossier/raquette-original.f64" "$dossier/raquette-rust.f64"
octets=$(stat -f %z "$dossier/raquette-original.f64")
test "$octets" -gt 9000000
echo "RICOCHEY C1, raquette et service, 65536 pas, $((octets/8)) valeurs identiques bit à bit"
