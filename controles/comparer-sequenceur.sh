#!/bin/bash
# Mesures et jingles de C1 : code d'origine contre Rust, octet pour octet.
# À lancer après env.sh. SEQUENCEUR_RUST remplace l'exécutable Rust (fautes volontaires).
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
f="${C1_MAC_TEMOIN:?}/source/ferro"
p="$f/heritage/moteur"
tmp=$(mktemp -d "${TMPDIR:-/tmp}/sequenceur.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
xcrun clang++ -std=c++20 -O2 -ffp-contract=off -Wall -I"$f" -I"$p/Public" "$ici/sequenceur-c1.cpp" \
    "$p"/Private/{RicocheySynthMusic,RicocheyUserSettings}.cpp -o "$tmp/original"
# Partie 10 : Son.cpp entier avec les drapeaux du client C1, comme construire.sh.
PYTHONDONTWRITEBYTECODE=1 python3 "$f/niveaux.py" "$tmp"
xcrun clang++ -DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1 \
    -arch arm64 -mmacosx-version-min=15.0 -std=c++20 -O2 -ffp-contract=off -I"$f" -I"$tmp" -I"$p/Public" \
    "$ici/sequenceur-son-c1.cpp" "$f"/{Simulation,Niveaux,Partie,Portes,Progression}.cpp \
    "$p"/Private/{RicocheyAutoPilotBrain,RicocheyModeCatalog}.cpp -o "$tmp/client"
rust=${SEQUENCEUR_RUST:-}
if [ -z "$rust" ]; then
    cargo build --release -q --manifest-path "$ici/../Cargo.toml" -p ricochey --example sequenceur
    rust="${CARGO_TARGET_DIR:-$ici/../target}/release/examples/sequenceur"
fi
# Le flux dépasse un gigaoctet : il passe par des tubes, rien ne reste sur le disque.
partie() {
    local t="$tmp/$1" a b ea=0 eb=0 ec=0 temoin=original
    [ "$1" != 10 ] || temoin=client
    mkfifo "$t.a" "$t.b"
    "$tmp/$temoin" "$1" >"$t.a" 2>"$t.na" & a=$!
    "$rust" "$1" >"$t.b" 2>"$t.nb" & b=$!
    cmp "$t.a" "$t.b" || ec=$?
    wait $a || ea=$?
    wait $b || eb=$?
    [ "$ea$eb$ec" = 000 ] && cmp -s "$t.na" "$t.nb" && return
    echo "partie $1 : écart (original $ea, Rust $eb, cmp $ec)"
    return 1
}
echec=0
for groupe in "0 1 2 3" "4 5 6 7" "8 9 10 11"; do
    pids=()
    for k in $groupe; do partie "$k" & pids+=($!); done
    for pid in "${pids[@]}"; do wait "$pid" || echec=1; done
done
[ $echec = 0 ] || exit 1
octets=$(cat "$tmp"/*.na | awk '{s+=$1} END {printf "%.0f", s}')
test "$octets" -gt 1000000000
echo "RICOCHEY C1, séquenceur : 5817 mesures, 11231 jingles et 800000 hauteurs, $octets octets identiques"
