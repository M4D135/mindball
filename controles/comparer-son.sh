#!/bin/bash
set -euo pipefail
tmp="${1:?dossier de compilation}"
origine="$2/source/ferro"
client="$3/source/ferro"
mkdir -p "$tmp"
xcrun clang++ -std=c++20 -ffp-contract=off -O2 -Wall -Wextra -DMIRAGE_REF="\"$origine/MirageSon.hpp\"" -DDUB_REF="\"$origine/DubGanja.hpp\"" -I"$client" \
   controles/son-c1.cpp "$FERRO_RUST_LIB/libricochey.a" "@$(cd "$(dirname "$0")" && pwd)/liens-mac.rsp" -o "$tmp/comparer-son"
"$tmp/comparer-son"
