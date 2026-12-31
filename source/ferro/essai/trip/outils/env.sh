# À sourcer : chemins de la version finale, dossier personnel jetable, raccourcis.
#   . source/ferro/essai/trip/outils/env.sh
C=${C:-$(git rev-parse --show-toplevel)}   # la copie (réglable : C=... devant)
V=${V:-$C/travail}; T=$V/trips         # le dossier de travail : constructions, films, photos
NOM=${NOM:-final}
S=$C/source/ferro/essai/trip          # les sources de l'essai
JEU=$(sed -n 's/^#define TRIP_NOM "\(.*\)".*/\1/p' "$S/Nom.hpp")   # le nom de l'application
A="$T/sortie/$NOM/$JEU.app/Contents/MacOS/$JEU"
O=$T/sortie/$NOM/outils               # mesurer, mesurer-son
PL=$V/essai/obj/planche
export CFFIXED_USER_HOME=$T/domicile/$NOM
mkdir -p "$CFFIXED_USER_HOME" "$O" "$T/tmp"
construire() { ( cd "$C" && env -u CFFIXED_USER_HOME CLANG_MODULE_CACHE_PATH=$T/sortie/$NOM/clang TMPDIR=$T/tmp/ \
    bash source/ferro/essai/trip/construire.sh "$T/sortie/$NOM" ); }
outils() {
  # Un seul répertoire Cargo pour les outils d'analyse de Ferro.
  local cible="${CARGO_TARGET_DIR:-$C/ferro-rust/target}" nom
  env -u CFFIXED_USER_HOME cargo build --locked --offline --release --target-dir "$cible" \
      --manifest-path "$C/ferro-rust/Cargo.toml" -p ferro-ressources \
      --example mesurer --example mesurer-son --example comparer || return 1
  for nom in mesurer mesurer-son comparer; do
      cp "$cible/release/examples/$nom" "$O/$nom" || return 1
  done
  [ -x "$O/capture.dylib" ] && [ ! "$S/outils/capture.mm" -nt "$O/capture.dylib" ] || xcrun clang++ -std=c++20 -O2 -fobjc-arc -dynamiclib "$S/outils/capture.mm" -framework Foundation -framework CoreGraphics -framework ImageIO -lcompression -o "$O/capture.dylib"
}
# Les bancs sans image, liés aux objets de la dernière construction : bancCloisons (l'attente devant les cloisons),
# bancMurs (sur quoi la boule rebondit).
banc() {
  local nom=$1 f=$C/source/ferro obj=$T/sortie/$NOM/obj l=() o; shift
  for o in "$obj"/*.o; do case "${o##*/}" in Mac.mm.o|Hud.cpp.o|Sortie.mm.o|Sauvegarde.mm.o) ;; *) l+=("$o");; esac; done
  xcrun clang++ -w -DRICOCHEY_ESSAI=1 -DRICOCHEY_TRIP=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_VOYAGE_DIRECT=1 -arch arm64 -mmacosx-version-min=15.0 \
    -std=c++20 -O2 -ffp-contract=off -I"$f" -I"$obj" -I"$f/heritage/moteur/Public" -I"$T/sortie/$NOM/semis/include" "$S/outils/$nom.cpp" "${l[@]}" \
    "$T/sortie/$NOM/semis/libsemis.a" -framework Cocoa -framework Security -framework AudioToolbox -o "$O/$nom" && "$O/$nom" "$@"
}
bancCloisons() { banc banc-cloisons "$@"; }
bancMurs() { banc banc-murs "$@"; }
