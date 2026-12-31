#!/bin/bash
# Sorties audio de C1 : Sortie.mm et windows/Sortie.cpp d'origine contre
# sortie_mac.rs et sortie_win.rs, sur un faux système audio. Aucun son.
# Après env.sh. Paramètre facultatif : dossier temporaire.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
dest=${1:-${SORTIES:?}/sorties}
mac="${C1_MAC_TEMOIN:?}/source/ferro" win="${C1_WIN_TEMOIN:?}/source/ferro"
mkdir -p "$dest"
# Graine et nombre de séances. La première ligne sert aussi à la couverture.
tirages=("0x9E3779B97F4A7C15 2500" "1 700" "0xFFFFFFFFFFFFFFFF 700" "20261222 700")
(cd "$ici/.." && cargo build -q --release --locked -p ricochey --example sorties)
rust="${CARGO_TARGET_DIR:-$ici/../target}/release/examples/libsorties.a"
cxx=(xcrun clang++ -arch arm64 -std=c++20 -O2 -ffp-contract=off -Wall -Wextra)
mesure=(-fprofile-instr-generate -fcoverage-mapping)
# Les bibliothèques d'Apple utiles au reste de la crate ; jamais AudioToolbox.
apple=(-Wl,-dead_strip -framework Cocoa -framework Metal -framework IOKit -framework CoreFoundation -framework GameController -framework Security)

"${cxx[@]}" -I"$ici/faux-win" -fsyntax-only "$ici/abi-sorties.cpp"
if [ -x "${CXX_WINDOWS:-}" ]; then
    "$CXX_WINDOWS" -std=c++20 -fsyntax-only "$ici/abi-sorties.cpp"
    echo "En-têtes Win32 : faux et MinGW concordent"
fi
for s in mac win; do
    if [ $s = mac ]; then f=$mac origine="$mac/Sortie.mm" arc=-fobjc-arc; else f=$win origine="$win/windows/Sortie.cpp" arc=-I"$ici/faux-win"; fi
    p="$f/heritage/moteur/Public"
    "${cxx[@]}" "$arc" "${mesure[@]}" -I"$f" -I"$p" -c "$origine" -o "$dest/$s.o"
    "${cxx[@]}" -I"$f" -I"$p" "$ici/sorties-$s.cpp" "$dest/$s.o" "${mesure[@]}" -o "$dest/$s-original"
    "${cxx[@]}" -DBANC_RUST -DBANC_OUVRIR=banc_ouvrir_$s -DBANC_FERMER=banc_fermer_$s -I"$f" -I"$p" \
        "$ici/sorties-$s.cpp" "$rust" "${apple[@]}" -o "$dest/$s-rust"
    for v in original rust; do
        if otool -L "$dest/$s-$v" | grep -Eq 'AudioToolbox|CoreAudio'; then echo "$s-$v est lié au vrai système audio"; exit 1; fi
    done
    if nm "$dest/$s-original" | grep -q ricochey; then echo "du code Rust est lié au témoin $s"; exit 1; fi
    for tirage in "${tirages[@]}"; do
        read -r graine seances <<<"$tirage"
        profil="$dest/$s-original.profraw"; [ "$tirage" = "${tirages[0]}" ] || profil=/dev/null
        for v in original rust; do
            LLVM_PROFILE_FILE="$profil" "$dest/$s-$v" "$graine" "$seances" >"$dest/$s-$v.flux" 2>"$dest/$s-$v.txt" ||
                { cat "$dest/$s-$v.txt"; exit 1; }
        done
        cmp "$dest/$s-original.flux" "$dest/$s-rust.flux"
        cmp "$dest/$s-original.txt" "$dest/$s-rust.txt"
        echo "Sortie $s identique, graine $graine : $(cat "$dest/$s-rust.txt")"
    done
    xcrun llvm-profdata merge "$dest/$s-original.profraw" -o "$dest/$s.profdata"
    xcrun llvm-cov report "$dest/$s-original" -instr-profile="$dest/$s.profdata" "$origine" >"$dest/$s-couverture.txt"
    xcrun llvm-cov show "$dest/$s-original" -instr-profile="$dest/$s.profdata" -show-branches=count "$origine" >"$dest/$s-lignes.txt"
    awk '/^TOTAL/{print "  original couvert : lignes "$10", branches "$13}' "$dest/$s-couverture.txt"
    rm "$dest/$s"-{original,rust}.flux "$dest/$s-original.profraw"
done
