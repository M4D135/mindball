#!/bin/bash
# Application Mac de C1 : l'application d'origine contre celle en Rust, les
# deux vrais exécutables dans le même paquet. S'exécute seul après env.sh.
# Rien ne s'affiche et rien ne sonne ; les profils sont neufs et temporaires.
#
# 1. Contrôles de l'original (--essai) hors écran : campagne du Voyage et ses
#    six captures synchronisées, clavier, manette, départs du titre. Sont
#    comparés les commandes Metal, les textures, les pixels de chaque image,
#    les captures, les sauvegardes et le texte affiché.
# 2. Application normale, pilotée par des évènements d'AppKit (voir
#    hote-mac-pilote.mm) : mêmes comparaisons, plus l'état de la fenêtre après
#    chaque geste, les boîtes de confirmation, les fichiers et le son.
#
# L'original de la partie 1 porte ricochey-voyage-essai-seul.patch, qui fixe
# l'horloge et la musique de --essai ; celui de la partie 2 est intact.
# GRAINE et TAILLE changent les gestes, SCENARIOS et ESSAIS en choisissent une
# partie (« aucun » pour rien). COUVERTURE=1 mesure la part de Mac.mm
# exécutée, FAUTES=1 essaie des erreurs volontaires, GARDER=1 garde tout.
# PAQUET_RUST_PRETE désigne un paquet Rust déjà prêt (construire-rico.sh) :
# il remplace la compilation de l'exécutable et l'installation dans le
# paquet d'origine ; les paquets d'origine et les bibliothèques sont
# toujours construits ici.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
lot="${LOT:?charger env.sh}"
banc="$lot/banc"
graine=${GRAINE:-20261224} taille=${TAILLE:-1}
cible="${CARGO_TARGET_DIR:-$ici/../target}"
drapeaux=(-DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1)
app="${PAQUET_RUST_PRETE:-$banc/${PAQUET_RUST:-Rust}.app}"
mkdir -p "$banc" "${TMPDIR:-/tmp}"
export RELEVE_DELAI="${DELAI:-900}"

# Même paquet que l'original : ressources, Info.plist et version minimale de macOS.
version() { xcrun vtool -show-build "$1/Contents/MacOS/Ricochey" | awk '$1=="minos"||$1=="sdk"{printf "%s %s ",$1,$2}'; }
installer() { # exécutable Rust
    rm -rf "${app:?}"
    cp -cR "$lot/build-intact/Ricochey.app" "$app"
    cp "$1" "$app/Contents/MacOS/Ricochey"
    codesign --force --sign - "$app" 2>/dev/null
    [ "$(version "$app")" = "$(version "$lot/build-intact/Ricochey.app")" ]
}
preparer() {
    # Paquets d'origine, compilés par leur propre script depuis des copies.
    paquet() { # copie des sources, dossier de sortie, correctif
        if [ ! -d "$1" ]; then # sous un autre nom tant que le correctif n'est pas posé
            rm -rf "${1:?}.partiel"
            cp -cR "${C1_MAC_TEMOIN:?}" "$1.partiel"
            [ -z "$3" ] || (cd "$1.partiel" && patch -s -p1 <"$3")
            mv "$1.partiel" "$1"
        fi
        [ -x "$2/Ricochey.app/Contents/MacOS/Ricochey" ] ||
            RICOCHEY_CANDIDAT_VOYAGE=1 lourd bash "$1/source/ferro/construire.sh" "$2" >"$2.log" 2>&1
    }
    paquet "$lot/temoin-essai" "$lot/build-temoin" "$ici/../integrations/ricochey-voyage-essai-seul.patch"
    paquet "$lot/temoin-intact" "$lot/build-intact" ""
    f="$lot/temoin-intact/source/ferro"
    bibliotheque() { # nom, source, options
        local nom="$banc/$1" source="$ici/$2"
        shift 2
        [ "$nom" -nt "$source" ] || lourd xcrun clang++ -arch arm64 -mmacosx-version-min=15.0 -std=c++20 -O2 -w \
            -fno-objc-arc -dynamiclib "$source" "$@" -framework Cocoa -framework Metal -o "$nom"
    }
    bibliotheque libreleve.dylib rendu-mac-releve.mm
    bibliotheque libpilote.dylib hote-mac-pilote.mm -framework MetalKit -framework AudioToolbox -framework GameController \
        -framework QuartzCore -framework Security
    bibliotheque libguide.dylib hote-mac-guide.mm -ffp-contract=off -fno-access-control "${drapeaux[@]}" -I"$f" \
        -I"$f/heritage/moteur/Public" -undefined dynamic_lookup
    [ "$banc/lancer" -nt "$ici/rendu-mac-lancer.c" ] || xcrun clang -O2 "$ici/rendu-mac-lancer.c" -o "$banc/lancer"
    if [ -n "${PAQUET_RUST_PRETE:-}" ]; then
        [ -x "$app/Contents/MacOS/Ricochey" ] || { echo "Paquet Rust déjà prêt illisible : $app" >&2; exit 1; }
    else
        rust="${RUST_HOTE:-}"
        if [ -z "$rust" ]; then
            (cd "$ici/.." && lourd cargo build -q --release --offline -p ricochey-natif --bin ricochey-mac)
            rust="$cible/release/ricochey-mac"
        fi
        installer "$rust"
    fi
    rm -rf "${banc:?}/gestes"
    python3 -B "$ici/hote-mac-scenarios.py" "$banc/gestes" "$graine" "$taille"
}

# Lance une application sous relevé ; code de sortie dans « code ».
lancer() { # paquet, dossier, bibliothèques de plus, variables et arguments
    local paquet=$1 d=$2 libs="$banc/libreleve.dylib:$banc/libpilote.dylib$3"
    shift 3
    rm -rf "${d:?}/releve"
    mkdir -p "$d/tmp" "$d/releve"
    # Les commandes passent par un tube : jusqu'à un gigaoctet par scénario.
    local resume=
    if [ -z "${BRUT:-}" ]; then
        mkfifo "$d/releve/commandes.txt"
        # Tenu ouvert ici : un programme mort avant son relevé ne bloque personne.
        exec 9<>"$d/releve/commandes.txt"
        python3 -B "$ici/hote-mac-resumer.py" <"$d/releve/commandes.txt" >"$d/commandes.txt" 9>&- & resume=$!
    fi
    code=0
    env "$@" RELEVE_INSERER="$libs" RELEVE_DOSSIER="$d/releve" RELEVE_PAS=0 PILOTE_TMP="$d/tmp" \
        PILOTE_JOURNAL="$d/journal.txt" "$banc/lancer" "$paquet/Contents/MacOS/Ricochey" \
        ${ARGUMENT:+"$ARGUMENT"} >"$d/sortie.txt" 2>&1 9>&- || code=$?
    if [ -n "$resume" ]; then
        exec 9>&-
        wait "$resume"
        rm -f -- "$d/releve/commandes.txt"
    fi
}
memes() { # dossiers des deux applications
    local x ok=0
    for x in commandes.txt releve/textures.bin releve/pixels.txt journal.txt sortie.txt; do
        cmp "$1/$x" "$2/$x" || ok=1
    done
    diff -rq "$1/tmp" "$2/tmp" || ok=1
    return $ok
}
bilan() { # dossier
    echo "$(wc -l <"$1/releve/pixels.txt" | tr -d ' ') images," \
        "$(awk '{n+=$(NF-1)} END {print n}' "$1/commandes.txt") commandes Metal"
}

variables() { # contrôle de --essai
    local q=RICOCHEY_QA
    case $1 in
    campagne) echo "${q}_CAMPAGNE=oui" ;;
    campagne-rythme) echo "${q}_CAMPAGNE=oui" ;;
    clavier) echo "${q}_CLAVIER=oui" ;;
    croisiere) echo "${q}_CLAVIER=oui ${q}_VERIF_CROISIERE=oui" ;;
    manette-paysage | manette-compact) echo "${q}_MANETTE=${1#manette-}" ;;
    demo) echo "${q}_CHOIX_VOL=demo ${q}_DEMO_COMPLETE=oui" ;;
    voyage | infini) echo "${q}_CHOIX_VOL=$1 ${q}_DEMO_COMPLETE=oui" ;;
    vol) echo "${q}_FX=oui ${q}_DEMO_COMPLETE=oui" ;;
    vol-confort) echo "${q}_FX=confort ${q}_DEMO_COMPLETE=oui" ;;
    ordinaire) echo "${q}_AA=non ${q}_DEMO_COMPLETE=oui" ;;
    long) echo "${q}_VOYAGE_LONG=oui ${q}_TABLEAU=non" ;;
    *) echo "contrôle inconnu : $1" >&2; return 2 ;;
    esac
}
essayer() { # contrôle, paquet, dossier
    local d=$3 profil= plus=()
    mkdir -p "$d/captures"
    case $1 in campagne*)
        # La campagne exige un profil neuf sous /tmp, retiré après usage.
        profil=$(mktemp -d /tmp/ricochey-profil-ui.XXXXXXXX)
        plus=(RICOCHEY_QA_PROFIL="$profil/Profil.plist" FERRO_PHASES="$(rythme "$1")" FERRO_RELIRE=1)
        ;;
    esac
    # shellcheck disable=SC2046
    ARGUMENT=--essai lancer "$2" "$d" "" $(variables "$1") ${plus[@]+"${plus[@]}"} RICOCHEY_QA_HORS_ECRAN=oui \
        RICOCHEY_CAPTURES="$d/captures"
    echo "code $code" >>"$d/sortie.txt"
    # Lignes que l'original écrit depuis son rendu, déjà comparé par comparer-rendu-mac.sh.
    sed -i '' -E '/^(FRACTAL|CONTE|OEIL|RAMURE) :/d' "$d/sortie.txt"
    if [ -n "$profil" ]; then
        for x in Profil.plist Voyage-Prisme-Loot3.sauve; do
            [ ! -e "$profil/$x" ] || mv "$profil/$x" "$d/tmp/"
        done
        rmdir "$profil"
    fi
}
# Phases musicales de la campagne : enregistrées, muettes, ou un rythme fabriqué.
rythme() {
    [ "$1" = campagne-rythme ] || { echo "$ici/rythme-voyage.txt"; return; }
    python3 -B - "$banc/rythme.txt" <<'PY'
import math, struct, sys
f32 = lambda x: repr(struct.unpack("f", struct.pack("f", x))[0])
with open(sys.argv[1], "w") as f:
    for i in range(12, 2012):
        basses = f32(0.5 + 0.5 * math.sin(i * 0.31))
        f.write(f"{i} {f32(i * 0.0437 % 1)} {f32(i * 0.0109 % 1)} {basses} {int(i % 97 not in range(40, 52))}\n")
PY
    echo "$banc/rythme.txt"
}
comparer_essai() { # contrôle
    local d="$banc/essai-$1"
    rm -rf "${d:?}"
    essayer "$1" "${TEMOIN_ESSAI:-$lot/build-temoin/Ricochey.app}" "$d/c"
    [ -z "${TEMOIN_SEUL:-}" ] || return 0
    essayer "$1" "$app" "$d/r"
    memes "$d/c" "$d/r"
    diff -rq "$d/c/captures" "$d/r/captures"
    echo "RICOCHEY C1, application Mac, --essai $1 : $(bilan "$d/c")," \
        "$(find "$d/c/captures" -name '*.png' | wc -l | tr -d ' ') captures PNG identiques, $(tail -1 "$d/c/sortie.txt")"
    [ -n "${GARDER:-}" ] || rm -rf "${d:?}"
}

# Une application pilotée ; « relancer » la redémarre avec ses fichiers.
piloter() { # scénario, paquet, dossier, bibliothèques, fichier de gestes
    local d=$3 n=0 partie gestes=$5
    rm -rf "${d:?}"
    mkdir -p "$d/tmp/Ricochey-Voyage-C1/Ricochey FERRO" "$d/parties"
    if [ -n "$(ls "$banc/gestes/$1.depart")" ]; then
        cp "$banc/gestes/$1.depart/"* "$d/tmp/Ricochey-Voyage-C1/Ricochey FERRO/"
    else
        rmdir "$d/tmp/Ricochey-Voyage-C1/Ricochey FERRO" "$d/tmp/Ricochey-Voyage-C1"
    fi
    awk -v d="$d/parties" 'BEGIN{n=0} /^relancer/{n++; next} {print >(d "/" n ".txt")}' "$gestes"
    for partie in "$d/parties/"[0-9].txt; do
        n=$(basename "$partie" .txt)
        ARGUMENT='' lancer "$2" "$d" "$4" $(sed -n 's/^#env //p' "$partie") PILOTE_SCENARIO="$partie" \
            PILOTE_RESOLU="$d/resolu.$n" GUIDE_ETATS="$d/etats.txt"
        echo "code $code" >>"$d/sortie.txt"
        for x in commandes.txt releve/textures.bin releve/pixels.txt journal.txt sortie.txt; do
            cat "$d/$x" >>"$d/cumul-$(basename "$x")"
        done
        sed -n '/^#env /p' "$partie" >"$d/env.$n"
    done
    for x in commandes.txt journal.txt sortie.txt; do mv "$d/cumul-$x" "$d/$x"; done
    for x in textures.bin pixels.txt; do mv "$d/cumul-$x" "$d/releve/$x"; done
    # Les mêmes parties, gestes résolus, pour l'autre application.
    for partie in "$d/resolu."[0-9]; do
        n=${partie##*.}
        [ "$n" = 0 ] || echo relancer
        cat "$d/env.$n" "$partie"
    done >"$d/resolu"
}
comparer() { # scénario
    local d="${RACINE:-$banc}/$1"
    rm -rf "${d:?}"
    piloter "$1" "${TEMOIN:-$lot/build-intact/Ricochey.app}" "$d/c" ":$banc/libguide.dylib" "$banc/gestes/$1.txt"
    [ -z "${TEMOIN_SEUL:-}" ] || return 0
    piloter "$1" "$app" "$d/r" "" "$d/c/resolu"
    memes "$d/c" "$d/r"
    echo "RICOCHEY C1, application Mac, graine $graine, taille $taille, $1 : $(grep -c '^>' "$d/c/journal.txt") gestes," \
        "$(bilan "$d/c"), $(wc -l <"$d/c/journal.txt" | tr -d ' ') lignes de journal identiques"
    [ -n "${GARDER:-}" ] || rm -rf "${d:?}"
}

rejouer() { # scénario : l'application Rust contre un original déjà joué
    local d="$banc/fautes/$1"
    piloter "$1" "$app" "$d/r" "" "$d/c/resolu"
    memes "$d/c" "$d/r"
}

# Un scénario à la fois, les deux applications sous le même tour de carte graphique.
if [ -n "${SOUS_GPU:-}" ]; then
    "$@"
    exit
fi
sous_gpu() { SOUS_GPU=1 gpu bash "$ici/comparer-hote-mac.sh" "$@"; }
if [ -n "${REJOUER:-}" ]; then
    # Pour hote-mac-fautes.py : RUST_HOTE est l'exécutable à essayer.
    app="$banc/Faute.app"
    installer "${RUST_HOTE:?}"
    PAQUET_RUST=Faute sous_gpu rejouer "$REJOUER"
    exit
fi
preparer
if [ "${COUVERTURE:-0}" = 1 ]; then
    # L'original intact, compilé avec les compteurs de couverture, joue seul.
    cv="$banc/couverture"
    rm -rf "${cv:?}"
    mkdir -p "$cv/gen" "$cv/profils"
    cp -cR "$lot/build-intact/Ricochey.app" "$cv/Ricochey.app"
    python3 -B "$f/niveaux.py" "$cv/gen" >/dev/null
    p="$f/heritage/moteur"
    lourd xcrun clang++ "${drapeaux[@]}" -arch arm64 -mmacosx-version-min=15.0 -std=c++20 -O2 -ffp-contract=off -fobjc-arc \
        -fprofile-instr-generate -fcoverage-mapping -w -I"$f" -I"$cv/gen" -I"$p/Public" \
        "$f"/{Mac.mm,Menu.mm,Sortie.mm,Simulation.cpp,Niveaux.cpp,Partie.cpp,Portes.cpp,Son.cpp,Progression.cpp,Sauvegarde.mm,MiseAJour.mm} \
        "$p"/Private/{RicocheyAutoPilotBrain,RicocheyGamepadControls,RicocheyModeCatalog}.cpp \
        -framework Cocoa -framework Metal -framework MetalKit -framework QuartzCore -framework AudioToolbox \
        -framework GameController -framework ImageIO -framework CoreText -framework Security \
        -o "$cv/Ricochey.app/Contents/MacOS/Ricochey"
    codesign --force --sign - "$cv/Ricochey.app" 2>/dev/null
    export TEMOIN_SEUL=1 TEMOIN="$cv/Ricochey.app" TEMOIN_ESSAI="$cv/Ricochey.app"
    export LLVM_PROFILE_FILE="$cv/profils/%p.profraw"
fi
if [ "${FAUTES:-0}" = 1 ]; then
    rm -rf "${banc:?}/fautes"
    for s in $(python3 -B "$ici/hote-mac-fautes.py" --liste); do TEMOIN_SEUL=1 RACINE="$banc/fautes" sous_gpu comparer "$s"; done
    code=0
    python3 -B "$ici/hote-mac-fautes.py" || code=$?
    rm -rf "${banc:?}/fautes" "${banc:?}/Faute.app"
    exit $code
fi
read -ra essais <<<"${ESSAIS:-campagne campagne-rythme clavier croisiere manette-paysage manette-compact demo voyage infini vol vol-confort ordinaire long}"
read -ra scenarios <<<"${SCENARIOS:-$(python3 -B "$ici/hote-mac-scenarios.py" . 0 0 --liste)}"
echecs=
for s in "${essais[@]}"; do [ "$s" = aucun ] || sous_gpu comparer_essai "$s" || echecs+=" $s"; done
for s in "${scenarios[@]}"; do [ "$s" = aucun ] || sous_gpu comparer "$s" || echecs+=" $s"; done
[ -z "$echecs" ] || { echo "Écarts :$echecs" >&2; exit 1; }
if [ "${COUVERTURE:-0}" = 1 ]; then
    xcrun llvm-profdata merge "$cv"/profils/*.profraw -o "$cv/fusion"
    xcrun llvm-cov export -format=lcov "$cv/Ricochey.app/Contents/MacOS/Ricochey" "-instr-profile=$cv/fusion" \
        "$f/Mac.mm" "$f/FormatFenetre.hpp" "$f/Attract.hpp" "$f/VoyageLootUI.hpp" >"$cv/mac.lcov"
    unifdef -l -URICOCHEY_VIRAGES_LOCAL -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1 -URICOCHEY_STORE_PREFLIGHT \
        -URICOCHEY_QA "$f/Mac.mm" >"$cv/sans-qa.mm" || true
    python3 -B "$ici/hote-mac-couverture.py" "$f/Mac.mm" "$cv/sans-qa.mm" "$cv/mac.lcov" |
        tee "${SORTIES:-$cv}/hote-mac-couverture.txt" | sed '/^---/q'
    rm -rf "${cv:?}"
fi
