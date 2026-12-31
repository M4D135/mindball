#!/bin/bash
set -eu
dossier=${1:?Dossier temporaire}
ref=${2:?Dépôt original}
port=${3:?Dépôt traduit}
temoin="$(cd "$(dirname "$0")" && pwd)/bonus-c1.cpp"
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
      ${lier[@]+"${lier[@]}"} -o "$dossier/bonus-$version"
  "$dossier/bonus-$version" >"$dossier/bonus-$version.f64"
done
cmp "$dossier/bonus-original.f64" "$dossier/bonus-rust.f64"
octets=$(stat -f %z "$dossier/bonus-original.f64")
test "$octets" -gt 9000000
echo "RICOCHEY C1, bonus et aimants, 8192 scénarios, $((octets/8)) valeurs identiques bit à bit"
