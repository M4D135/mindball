#!/bin/bash
set -eu
dossier=${1:?Dossier temporaire}
ref=${2:?Dépôt original}
port=${3:?Dépôt traduit}
source_test="$(cd "$(dirname "$0")" && pwd)/pilote-c1.cpp"
mkdir -p "$dossier"
for version in original rust;do
  racine="$ref"
  lier=()
  if [ "$version" = rust ]; then
    racine="$port"
    lier=("$FERRO_RUST_LIB/libricochey.a" "@$(cd "$(dirname "$0")" && pwd)/liens-mac.rsp")
  fi
  f="$racine/source/ferro"
  obj="$dossier/gen-$version"
  python3 "$f/niveaux.py" "$obj"
  xcrun clang++ -std=c++20 -ffp-contract=off -O2 -I"$f" -I"$obj" -I"$f/heritage/moteur/Public" \
      "$f/Niveaux.cpp" "$f/heritage/moteur/Private/RicocheyAutoPilotBrain.cpp" "$source_test" \
      ${lier[@]+"${lier[@]}"} -o "$obj/pilote"
  "$obj/pilote" >"$dossier/$version.valeurs"
done
python3 - "$dossier" <<'PY'
from pathlib import Path
import sys
a,b=[(Path(sys.argv[1])/(f+'.valeurs')).read_text().splitlines() for f in ('original','rust')]
assert len(a)==len(b)==16384+150*72
for t,nom in [('H','ouvertures'),('O','obstacles'),('P','pilotages')]:
    p=[(x,y) for x,y in zip(a,b) if x.startswith(t)]
    d=[(x,y) for x,y in p if x!=y]
    print(nom,len(p),'écarts',len(d))
    for x,y in d[:2]:
        print(x[:15],[(i,a,b) for i,(a,b) in enumerate(zip(x.split(),y.split())) if a!=b][:3])
assert a==b
PY
