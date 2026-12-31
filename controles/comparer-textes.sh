#!/bin/bash
# Textes et modes de C1 : C++ d'origine contre Rust. À lancer après env.sh.
# FAUTES=1 essaie aussi des erreurs volontaires ; COUVERTURE=1 mesure l'original.
set -eu
racine="$(cd "$(dirname "$0")/.." && pwd)"
f="${C1_MAC_TEMOIN:?}/source/ferro"
m="$f/heritage/moteur"
dest="${SORTIES:?}/textes"
mkdir -p "$dest/fautes"
for source in Private/Ricochey{Strings,ModeCatalog}.cpp Public/Ricochey{Strings,ModeCatalog}.h; do
    cmp "$m/$source" "${C1_WIN_TEMOIN:?}/source/ferro/heritage/moteur/$source"
done
python3 "$f/niveaux.py" "$dest"
# Noms des clés, pris dans l'énumération d'origine.
perl -0ne 's{//[^\n]*}{}g; /enum class ERicocheyText[^{]*\{(.*?)\bCount\b/s or die; print "CLE($_)\n" for $1 =~ /\w+/g' \
    "$m/Public/RicocheyStrings.h" >"$dest/Cles.inc"
test "$(wc -l <"$dest/Cles.inc")" -eq 119
mesurer=()
if [ "${COUVERTURE:-0}" = 1 ]; then mesurer=(-fprofile-instr-generate -fcoverage-mapping); fi
(cd "$racine" && cargo build -q --release --locked -p ricochey --example textes)
rust="${CARGO_TARGET_DIR:?}/release/examples/textes"
total=0
for edition in atelier publique; do
    # Atelier : drapeaux du client Mac de C1. Publique : aucun drapeau, défaut de CoreMinimal.h.
    drapeaux=()
    if [ $edition = atelier ]; then
        drapeaux=(-DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1)
    fi
    for packs in livres simules; do
        if [ $packs = livres ]; then niveaux=("$f/Niveaux.cpp"); else niveaux=(-DPACKS_SIMULES=1); fi
        nom="$dest/$edition-$packs"
        xcrun clang++ -std=c++20 -O2 -ffp-contract=off ${drapeaux[@]+"${drapeaux[@]}"} ${mesurer[@]+"${mesurer[@]}"} \
            -I"$f" -I"$dest" -I"$m/Public" "$racine/controles/textes-c1.cpp" "${niveaux[@]}" \
            "$m/Private/"{RicocheyModeCatalog,RicocheyUserSettings}.cpp -o "$nom"
        LLVM_PROFILE_FILE="$nom.profraw" "$nom" >"$nom.original" 2>"$nom.valeurs"
        "$rust" $edition $packs >"$nom.rust"
        cmp "$nom.original" "$nom.rust"
        total=$((total + $(cat "$nom.valeurs")))
    done
done
test "$total" -gt 3000000
echo "RICOCHEY C1, textes et modes : quatre variantes, $total valeurs identiques"

if [ "${COUVERTURE:-0}" = 1 ]; then
    for edition in atelier publique; do
        xcrun llvm-profdata merge "$dest/$edition-simules.profraw" -o "$dest/$edition.profdata"
        echo "Couverture de l'original, édition $edition"
        xcrun llvm-cov report "$dest/$edition-simules" -instr-profile="$dest/$edition.profdata" \
            "$m/Private/"Ricochey{Strings,ModeCatalog}.cpp
    done
fi

if [ "${FAUTES:-0}" = 1 ]; then
    copie="$dest/fautes"
    manquees=0
    essayer() { # nom, fichier, texte, remplacement
        cp "$racine/ricochey/src/"{textes,modes}.rs "$copie/"
        printf 'pub mod modes;\npub mod textes;\n' >"$copie/lib.rs"
        AVANT=$3 APRES=$4 perl -0pi -e 's/\Q$ENV{AVANT}\E/$ENV{APRES}/' "$copie/$2"
        if [ "$1" != aucune ] && cmp -s "$copie/$2" "$racine/ricochey/src/$2"; then echo "faute $1 non appliquée"; exit 1; fi
        rustc -A warnings --edition 2024 -O --crate-type rlib --crate-name ricochey "$copie/lib.rs" -o "$copie/libricochey.rlib"
        rustc -A warnings --edition 2024 -O --extern ricochey="$copie/libricochey.rlib" "$racine/ricochey/examples/textes.rs" -o "$copie/textes"
        local vue=non cas
        for cas in atelier-livres atelier-simules publique-livres publique-simules; do
            "$copie/textes" "${cas%-*}" "${cas#*-}" >"$copie/flux" 2>/dev/null || true
            cmp -s "$copie/flux" "$dest/$cas.original" || vue=oui
        done
        echo "faute $1 : détectée $vue"
        if [ "$1" = aucune ]; then test $vue = non; elif [ $vue = non ]; then manquees=1; fi
    }
    essayer aucune textes.rs '' ''
    essayer espace textes.rs '{0}/50  ·  INFINITO' '{0}/50 ·  INFINITO'
    essayer borne-langue textes.rs 'langue.clamp(0, LANGUES - 1)' 'langue.rem_euclid(LANGUES)'
    essayer borne-cle textes.rs '.min(Self::TOUS.len() - 1)' ' % Self::TOUS.len()'
    essayer nom-du-defi textes.rs 'Mode::DEFI => Texte::ModeDaily' 'Mode::DEFI => Texte::ModeInfinite'
    essayer genre-inconnu textes.rs '_ => Texte::KickerEpisode1' '_ => Texte::KickerDaily'
    essayer accent modes.rs '0.42, 1.00, 0.28' '0.42, 1.00, 0.28000003'
    essayer mode-inconnu modes.rs 'unwrap_or(&PRINCIPAUX[0])' 'unwrap_or(&PRINCIPAUX[3])'
    essayer reste-negatif modes.rs '(depart.wrapping_add(ecart) % nombre + nombre) % nombre' '(depart.wrapping_add(ecart) % nombre).abs()'
    essayer depart-du-defi modes.rs $'Mode::DEFI {\n        0' $'Mode::DEFI {\n        1'
    essayer pack-3 modes.rs '!episode_present(3)' '!episode_present(2)'
    essayer edition modes.rs 'Edition::Atelier => true' 'Edition::Atelier => definition(mode).disponible'
    essayer infini-verrouille modes.rs 'mode != Mode::INFINI || jeu_complet' 'mode != Mode::DEFI || jeu_complet'
    # Clés échangées avec leurs textes : la table reste la même, seuls les noms changent.
    essayer cles-echangees textes.rs $'LanguageFrench: "FRANCAIS", "FRANCAIS", "FRANCAIS";\n    LanguageEnglish:' \
        $'LanguageEnglish: "FRANCAIS", "FRANCAIS", "FRANCAIS";\n    LanguageFrench:'
    essayer colonnes-echangees textes.rs '$([$fr, $en, $es])' '$([$fr, $es, $en])'
    essayer taille-du-defi modes.rs 'taille: 5,' 'taille: 0,'
    essayer pack-1-exige modes.rs 'mode == Mode::EPISODE_3 && !episode_present(3)' '!episode_present(3)'
    test $manquees = 0
fi
