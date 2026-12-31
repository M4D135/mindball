#!/bin/bash
# Rendu Metal de RICOCHEY C1 sur Mac : client d'origine contre moteur Rust.
# S'exécute seul après env.sh. Hors écran, sans fenêtre ni son.
#
# Le client d'origine (copie du témoin avec le correctif d'essai, compilée par
# son propre construire.sh) joue la campagne Voyage. Deux bibliothèques
# glissées dedans, sans toucher à son code, relèvent l'état de chaque image et
# toutes ses commandes Metal. L'exemple Rust rejoue cet état avec le moteur,
# sous le même relevé. Sont comparés : les commandes (créations, passes,
# constantes, tracés), les octets de chaque niveau de chaque texture fixe, les
# pixels de la cible à chaque image, puis les captures PNG par pixels-ferro.
# Avant cela, sans carte graphique : ce que le rendu lit de la partie.
#
# SCENARIOS choisit les essais (« tous » pour la liste entière), PAS l'écart entre deux images
# gardées en octets bruts, COUVERTURE=1 mesure la part de Mac.mm exécutée,
# FAUTES=1 essaie des erreurs volontaires, PANNES=1 des ressources abîmées,
# GARDER=1 conserve les relevés.
set -eu
ici="$(cd "$(dirname "$0")" && pwd)"
lot="${LOT:?charger env.sh}"
banc="$lot/banc"
temoin="$lot/temoin-essai"
app="$lot/build-temoin"
cible="${CARGO_TARGET_DIR:-$ici/../target}"
drapeaux=(-DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1)
mkdir -p "$banc"

# Copie du témoin, jamais le témoin partagé.
if [ ! -d "$temoin" ]; then # sous un autre nom tant que le correctif n'est pas posé
    mkdir -p "${TMPDIR:-/tmp}"
    rm -rf "${temoin:?}.partiel"
    cp -cR "${C1_MAC_TEMOIN:?}" "$temoin.partiel"
    (cd "$temoin.partiel" && patch -s -p1 <"$ici/../integrations/ricochey-voyage-essai-seul.patch")
    mv "$temoin.partiel" "$temoin"
fi
f="$temoin/source/ferro"
if [ ! -x "$app/Ricochey.app/Contents/MacOS/Ricochey" ]; then
    RICOCHEY_CANDIDAT_VOYAGE=1 lourd bash "$f/construire.sh" "$app" >"$banc/construire.log" 2>&1
fi
c=(xcrun clang++ -arch arm64 -mmacosx-version-min=15.0 -std=c++20 -O2 -fno-objc-arc -dynamiclib)
if [ ! -e "$banc/libreleve.dylib" ] || [ "$ici/rendu-mac-releve.mm" -nt "$banc/libreleve.dylib" ]; then
    lourd "${c[@]}" "$ici/rendu-mac-releve.mm" -framework Foundation -framework Metal -o "$banc/libreleve.dylib"
fi
if [ ! -e "$banc/libetat.dylib" ] || [ "$ici/rendu-mac-etat.mm" -nt "$banc/libetat.dylib" ] ||
    [ "$banc/libreleve.dylib" -nt "$banc/libetat.dylib" ]; then
    lourd "${c[@]}" -ffp-contract=off -fno-access-control -w "${drapeaux[@]}" -I"$f" -I"$f/heritage/moteur/Public" \
        -undefined dynamic_lookup "$ici/rendu-mac-etat.mm" "$banc/libreleve.dylib" -framework Cocoa -framework Metal \
        -o "$banc/libetat.dylib"
fi
if [ ! -x "$banc/lancer" ] || [ "$ici/rendu-mac-lancer.c" -nt "$banc/lancer" ]; then
    lourd xcrun clang -O2 "$ici/rendu-mac-lancer.c" -o "$banc/lancer"
fi
rust="${RUST_BANC:-$cible/release/examples/rendu_mac_c1}"
[ -n "${RUST_BANC:-}${RUST_VOL:-}" ] || (cd "$ici/.." &&
    lourd cargo build -q --release --offline -p ricochey-natif --example rendu_mac_c1 &&
    lourd cargo build -q --release --offline -p ricochey-natif --features essais --example vol_c1 &&
    lourd cargo build -q --release --offline -p pixels-ferro)

# Ce que le rendu lit de la partie : Partie.cpp du témoin intact, sans carte
# graphique, contre rendu_mac::Vol::lire.
partie() { # exemple Rust
    local d="$banc/partie" o="${C1_MAC_TEMOIN:?}/source/ferro"
    mkdir -p "$d"
    if [ ! -x "$d/temoin" ] || [ "$ici/rendu-mac-vol.cpp" -nt "$d/temoin" ]; then
        python3 -B "$o/niveaux.py" "$d/gen" >/dev/null
        lourd xcrun clang++ -std=c++20 -O2 -ffp-contract=off -fno-access-control -w "${drapeaux[@]}" -I"$d/gen" -I"$o" \
            -I"$o/heritage/moteur/Public" "$ici/rendu-mac-vol.cpp" "$o"/{Partie,Simulation,Niveaux}.cpp \
            "$o/heritage/moteur/Private"/{RicocheyAutoPilotBrain,RicocheyUserSettings}.cpp "$o"/{Sauvegarde.mm,Progression.cpp} \
            -framework Foundation -framework Cocoa -o "$d/temoin"
    fi
    "$d/temoin" "$d/c.flux" 2>"$d/valeurs"
    "$1" "$d/r.flux"
    cmp "$d/c.flux" "$d/r.flux"
}

# Variables de chaque essai. Les réglages à « non » passent aux deux côtés.
variables() {
    local pose=RICOCHEY_QA_POSE capsule=RICOCHEY_QA_VITRAIL_CAPSULE q=RICOCHEY_QA
    case $1 in
    campagne) echo "${q}_CAMPAGNE=oui" ;;
    # Début de la campagne : premiers chocs sur les parois, puis sans leur relief.
    campagne-courte) echo "${q}_CAMPAGNE=oui RELEVE_FIN=220" ;;
    campagne-sans) echo "${q}_CAMPAGNE=oui ${q}_RELIEF_3D=non RELEVE_FIN=220" ;;
    # Campagne avec une musique audible : le décor suit un rythme fabriqué.
    campagne-rythme | campagne-rythme-2) echo "${q}_CAMPAGNE=oui RELEVE_FIN=320" ;;
    # Démonstration jusqu'au premier plan extérieur de la navette, puis retour au cockpit.
    demo) echo "${q}_CHOIX_VOL=demo ${q}_DEMO_COMPLETE=oui ${q}_OUVERTURE_NAVETTE=hd RELEVE_FIN=436" ;;
    navette-portrait) echo "${q}_OUVERTURE_NAVETTE=portrait" ;;
    navette-confort) echo "${q}_OUVERTURE_NAVETTE=confort" ;;
    clavier) echo "${q}_CLAVIER=oui" ;;
    manette) echo "${q}_MANETTE=paysage" ;;
    vol) echo "${q}_FX=oui" ;;
    vol-confort) echo "${q}_FX=confort" ;;
    vol-net) echo "${q}_FX=oui ${q}_AA=non" ;;
    vol-sans) echo "${q}_FX=oui ${q}_REFLET=non ${q}_AA=non ${q}_VARIANTES_MATIERE=non" \
        "${q}_COCKPIT_LUMIERE=non ${q}_TABLEAU=non ${q}_GPU_SYNC=oui" ;;
    fissure) echo "${q}_FX=fissure" ;;
    vitrail-vie) echo "$pose=vitrail-paysage $capsule=life" ;;
    vitrail-double) echo "$pose=vitrail-paysage $capsule=x2" ;;
    vitrail-colle) echo "$pose=vitrail-paysage $capsule=glue" ;;
    vitrail-brume) echo "$pose=vitrail-paysage $capsule=fog" ;;
    vitrail-jumelle) echo "$pose=vitrail-paysage $capsule=twin" ;;
    # Deux billes de plus, posées par le client.
    vitrail-multi) echo "$pose=vitrail-paysage $capsule=life ${q}_MIRAGE_MULTI=oui" ;;
    vitrail-multi-un) echo "$pose=vitrail-paysage $capsule=life ${q}_MIRAGE_MULTI=oui ${q}_MASQUE_MULTI=non" ;;
    vitrail-bleu) echo "$pose=vitrail-compact $capsule=realite-bleue" ;;
    vitrail-sans) echo "$pose=vitrail-paysage $capsule=life ${q}_PRISMES_SAS=non ${q}_RELIEFS_PRECOCES=non" ;;
    oeil) echo "$pose=oeil-vol" ;;
    oeil-sans) echo "$pose=oeil-vol ${q}_GLYPHES=non ${q}_ILLUSION_SOL=non ${q}_VOLUME_TEINTE=non ${q}_ECRAN=non" \
        "${q}_COCKPIT_3D=non" ;;
    oeil-net) echo "$pose=oeil-vol ${q}_REFRACTION=non ${q}_MASQUE_MULTI=non" ;;
    ramure) echo "$pose=ramure-vol" ;;
    conte) echo "$pose=conte-vol ${q}_STAGE=3" ;;
    conte-4 | conte-12 | conte-16 | conte-90) echo "$pose=conte-vol ${q}_CONTE_VOYAGE=${1#conte-}" ;;
    fractal-12 | fractal-24) echo "$pose=fractal-vol ${q}_STAGE=${1#fractal-}" ;;
    dub) echo "$pose=dub-vol" ;;
    dub-sans) echo "$pose=dub-vol ${q}_DUB_VISUEL=non" ;;
    # Vision tenue dans le virage du Voyage, avec la seconde raquette, puis juste avant le réacteur.
    vision-virage) echo "$pose=conte-vol ${q}_CONTE_VOYAGE=12 RELEVE_VISION=1:4300:twin" ;;
    vision-reacteur) echo "$pose=conte-vol ${q}_CONTE_VOYAGE=12 RELEVE_VISION=131:11400:realite-bleue" ;;
    # Autres points du virage : entrée, sortie avec la brume, puis Confort.
    vision-entree) echo "$pose=conte-vol ${q}_CONTE_VOYAGE=12 RELEVE_VISION=1:3890:glue" ;;
    vision-sortie) echo "$pose=conte-vol ${q}_CONTE_VOYAGE=12 RELEVE_VISION=1:5700:fog" ;;
    vision-confort) echo "${q}_FX=confort RELEVE_VISION=1:4700:twin RELEVE_FIN=80" ;;
    # Fenêtre redimensionnée en vol, d'un point à une grande vue, puis pendant une pause.
    tailles) echo "${q}_FX=oui" \
        "RELEVE_TAILLE=20:1:1,23:2.5:1.25,26:30.2:7.2,32:13.7:9.3,38:7.5:120,44:700:700,47:700:400,50:440.5:955.75,57:1500.4:300.6" ;;
    tailles-pause) echo "${q}_MANETTE=paysage" \
        "RELEVE_TAILLE=14:440.5:956.25,21:500:500,24:90.5:41.25,27:1100:690" ;;
    # Hors écran, le client s'arrête à 64 images ; cette variable, sans autre effet ici, l'emmène au bout de l'essai.
    *-longue) echo "$(variables "${1%-longue}") ${q}_DEMO_COMPLETE=oui" ;;
    chrome | serre | bassin | atelier | fantome | briques | objets-bonus-paysage | cockpit-compact | trame-amiga | \
        porte | alternateur) echo "$pose=$1" ;;
    *) echo "essai inconnu : $1" >&2; return 2 ;;
    esac
}
# Phases musicales relues par la campagne : celles enregistrées avec le
# banc, toutes muettes, ou un rythme fabriqué dont les valeurs décimales
# donnent les mêmes réels au client et à l'exemple Rust.
rythme() { # essai, dossier de l'essai
    [[ $1 = campagne-rythme* ]] || { echo "$ici/rythme-voyage.txt"; return; }
    [ -e "$2/rythme.txt" ] || python3 -B - "$2/rythme.txt" "$1" <<'PY'
import math, struct, sys
def f32(x):
    return repr(struct.unpack("f", struct.pack("f", x))[0])
with open(sys.argv[1], "w") as f:
    for i in range(12, 2012):
        if sys.argv[2] == "campagne-rythme-2":
            # Autre graine : phases quelconques, basses nulles ou pleines, silences courts.
            g = i * 2654435761 % 2**32 / 2**32
            f.write(f"{i} {f32(g)} {f32(1 - g)} {(0, 1, f32(g))[i % 3]} {int(i % 11 > 2)}\n")
            continue
        audible = int(i % 97 not in range(40, 52))
        f.write(f"{i} {f32(i * 0.0437 % 1)} {f32(i * 0.0109 % 1)} {f32(0.5 + 0.5 * math.sin(i * 0.31))} {audible}\n")
PY
    echo "$2/rythme.txt"
}
origine() { # essai, dossier du relevé
    local profil code=0 campagne=()
    # La campagne exige un profil neuf sous /tmp, retiré après usage.
    profil=$(mktemp -d /tmp/ricochey-profil-ui.XXXXXXXX)
    case $1 in campagne*) campagne=(RICOCHEY_QA_PROFIL="$profil/Profil.plist"
        FERRO_PHASES="$(rythme "$1" "$(dirname "$2")")" FERRO_RELIRE=1) ;; esac
    # shellcheck disable=SC2046
    env $(variables "$1") ${campagne[@]+"${campagne[@]}"} RICOCHEY_QA_HORS_ECRAN=oui RICOCHEY_CAPTURES="$2/captures" \
        RELEVE_INSERER="$banc/libreleve.dylib:$banc/libetat.dylib" RELEVE_DOSSIER="$2" RELEVE_PAS="${PAS:-16}" \
        gpu "$banc/lancer" "${CLIENT:-$app/Ricochey.app/Contents/MacOS/Ricochey}" --essai >"$2/journal.txt" 2>&1 || code=$?
    rm -f -- "$profil/Profil.plist" "$profil/Voyage-Prisme-Loot3.sauve"
    rmdir -- "$profil"
    # Le client finit par 0 (essai réussi ou écourté) ou 95 (nombre d'images atteint).
    [ $code = 0 ] || [ $code = 95 ] || { tail -5 "$2/journal.txt" >&2; echo "client d'origine : code $code" >&2; return 1; }
}
rejouer() { # essai, relevé d'origine, dossier du relevé
    local campagne=()
    # L'exemple recalcule le rythme du décor d'après les mêmes phases.
    case $1 in campagne*) campagne=(FERRO_PHASES="$(rythme "$1" "$(dirname "$3")")") ;; esac
    # shellcheck disable=SC2046
    env $(variables "$1") ${campagne[@]+"${campagne[@]}"} RELEVE_INSERER="$banc/libreleve.dylib" RELEVE_DOSSIER="$3" \
        RELEVE_PAS="${PAS:-16}" gpu "$banc/lancer" "$rust" "${RESSOURCES:-$app/Ricochey.app/Contents/Resources}" "$2" \
        "$3/captures" >"$3/journal.txt" 2>&1 || { tail -5 "$3/journal.txt" >&2; echo "moteur Rust en échec" >&2; return 1; }
    ! grep -q '^rendu_mac_c1 : ' "$3/journal.txt" || { tail -5 "$3/journal.txt" >&2; return 1; }
}
identiques() { # dossier d'un essai : relevés du client et du moteur
    local a="$1/temoin" b="$1/rust" i
    cmp "$a/commandes.txt" "$b/commandes.txt"
    cmp "$a/textures.bin" "$b/textures.bin"
    cmp "$a/pixels.txt" "$b/pixels.txt"
    for i in "$a"/images/*.bgra; do cmp "$i" "$b/images/$(basename "$i")"; done
    "$cible/release/pixels-ferro" "$a/captures" "$b/captures" >"$1/captures.csv" 2>/dev/null
    awk -F, 'NR>1 && $5!=0 {exit 1}' "$1/captures.csv" || { cat "$1/captures.csv"; return 1; }
    # Les fichiers PNG eux-mêmes, écrits par le même encodeur du système.
    for i in "$a"/captures/*.png; do cmp "$i" "$b/captures/$(basename "$i")"; done
}
comparer() { # essai
    local d="$banc/$1" a b
    a="$d/temoin" b="$d/rust"
    variables "$1" >/dev/null
    rm -rf "${d:?}"
    mkdir -p "$a/captures" "$b/captures"
    origine "$1" "$a"
    rejouer "$1" "$a" "$b"
    identiques "$d"
    echo "RICOCHEY C1, rendu Mac, $1 : $(tail -1 "$b/journal.txt")," \
        "$(wc -l <"$a/pixels.txt" | tr -d ' ') images," \
        "$(wc -l <"$a/commandes.txt" | tr -d ' ') commandes ($(wc -c <"$a/commandes.txt" | tr -d ' ') octets)," \
        "$(wc -c <"$a/textures.bin" | tr -d ' ') octets de textures, $(find "$a/images" -name '*.bgra' | wc -l | tr -d ' ') images brutes" \
        "et $(($(wc -l <"$d/captures.csv") - 1)) captures PNG identiques"
    # Les relevés se refont : ne garder que ceux d'un essai en échec, ou sur demande.
    [ "${GARDER:-0}" = 1 ] || rm -rf "${d:?}"
}
if [ "${REJOUER:-}" = partie ]; then
    partie "${RUST_VOL:?}"
    exit
fi
if [ -n "${REJOUER:-}" ]; then
    # Pour rendu-mac-fautes.py : rejoue un relevé d'origine déjà fait avec le moteur donné.
    d="$banc/fautes/$REJOUER"
    rm -rf "${d:?}/rust"
    mkdir -p "$d/rust/captures"
    rejouer "$REJOUER" "$d/temoin" "$d/rust" && identiques "$d"
    exit
fi
tous="campagne campagne-sans campagne-rythme demo navette-portrait navette-confort clavier manette vol vol-confort"
tous+=" vol-sans vol-net fissure"
tous+=" vitrail-vie vitrail-double vitrail-colle vitrail-brume vitrail-jumelle vitrail-bleu vitrail-sans oeil oeil-sans oeil-net ramure"
tous+=" conte conte-4 conte-12 conte-16 conte-90 fractal-12 fractal-24 dub dub-sans chrome serre bassin atelier fantome briques objets-bonus-paysage cockpit-compact"
tous+=" trame-amiga porte alternateur vision-virage vision-reacteur"
tous+=" vision-entree vision-sortie vision-confort tailles tailles-pause campagne-rythme-2"
tous+=" vitrail-multi vitrail-multi-un vol-longue ramure-longue oeil-longue conte-16-longue fractal-24-longue dub-longue vision-virage-longue vision-reacteur-longue"
# Sans choix, la campagne et les essais courts qui atteignent d'autres branches du dessin.
read -ra scenarios <<<"${SCENARIOS:-campagne campagne-rythme demo clavier vol-sans vitrail-vie oeil ramure conte serre vision-virage vision-reacteur tailles tailles-pause vitrail-multi}"
[ "${scenarios[*]}" != tous ] || read -ra scenarios <<<"$tous"
if [ "${COUVERTURE:-0}" = 1 ]; then
    # Le même client, compilé avec les compteurs de couverture ; seul l'original tourne.
    cv="$banc/couverture"
    rm -rf "${cv:?}"
    mkdir -p "$cv/gen" "$cv/profils"
    cp -cR "$app/Ricochey.app" "$cv/Ricochey.app"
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
    for s in "${scenarios[@]}"; do
        rm -rf "${cv:?}/essai"
        mkdir -p "$cv/essai/captures"
        CLIENT="$cv/Ricochey.app/Contents/MacOS/Ricochey" LLVM_PROFILE_FILE="$cv/profils/$s.profraw" PAS=0 \
            origine "$s" "$cv/essai"
    done
    xcrun llvm-profdata merge "$cv"/profils/*.profraw -o "$cv/fusion"
    xcrun llvm-cov export -format=lcov "$cv/Ricochey.app/Contents/MacOS/Ricochey" "-instr-profile=$cv/fusion" \
        "$f/Mac.mm" >"$cv/mac.lcov"
    python3 -B "$ici/rendu-mac-couverture.py" "$f/Mac.mm" "$cv/mac.lcov" | tee "${SORTIES:-$cv}/rendu-mac-couverture.txt" | sed -n '1,/^---/p'
    rm -rf "${cv:?}"
    exit 0
fi
if [ "${PANNES:-0}" = 1 ]; then
    # Ressources abîmées : le client et le moteur doivent s'arrêter sur le même message.
    d="$banc/pannes"
    rm -rf "${d:?}"
    mkdir -p "$d/sain/captures"
    origine chrome "$d/sain"
    while IFS='|' read -r nom geste fichiers; do
        rm -rf "${d:?}/Ricochey.app" "${d:?}/temoin" "${d:?}/rust"
        cp -cR "$app/Ricochey.app" "$d/Ricochey.app"
        mkdir -p "$d/temoin/captures" "$d/rust/captures"
        r="$d/Ricochey.app/Contents/Resources"
        for x in "$r"/$fichiers; do
            case $geste in
            retirer) rm -f -- "$x" ;;
            *) head -c "$geste" "$x" >"$d/court" && mv "$d/court" "$x" ;;
            esac
        done
        ! CLIENT="$d/Ricochey.app/Contents/MacOS/Ricochey" origine chrome "$d/temoin" 2>/dev/null ||
            { echo "panne « $nom » : le client d'origine ne s'arrête pas" >&2; exit 1; }
        ! RESSOURCES="$r" rejouer chrome "$d/sain" "$d/rust" 2>/dev/null ||
            { echo "panne « $nom » : le moteur Rust ne s'arrête pas" >&2; exit 1; }
        attendu=$(tail -1 "$d/temoin/journal.txt" | sed 's/^Ricochey: //')
        obtenu=$(grep '^rendu_mac_c1 : ' "$d/rust/journal.txt" | tail -1 | sed -e 's/^rendu_mac_c1 : //' -e 's/^image [0-9]* : //')
        [ -n "$attendu" ] && [ "$attendu" = "$obtenu" ] ||
            { echo "panne « $nom » : « $attendu » dans le client, « $obtenu » en Rust" >&2; exit 1; }
        echo "panne « $nom » : même arrêt, « $attendu »"
    done <<'LISTE'
environnement absent|retirer|Neons.rgba16f
environnement réduit à son en-tête|8|Neons.rgba16f
environnement tronqué|100000|Neons.rgba16f
maillage absent|retirer|Maillages/Ball.sommets
maillage tronqué|1000|Maillages/Bumper.sommets
masque ORME tronqué|1000|Surfaces/*_ORME.rgba
carte de couleur absente|retirer|Surfaces/*_BC.png
carte de normale illisible|100|Surfaces/*_N.png
LISTE
    rm -rf "${d:?}"
    exit 0
fi
if [ "${FAUTES:-0}" = 1 ]; then
    rm -rf "${banc:?}/fautes"
    for s in $(python3 -B "$ici/rendu-mac-fautes.py" --essais); do
        [ "$s" != partie ] || continue
        mkdir -p "$banc/fautes/$s/temoin/captures"
        origine "$s" "$banc/fautes/$s/temoin"
    done
    code=0
    python3 -B "$ici/rendu-mac-fautes.py" "$banc/fautes" || code=$?
    rm -rf "${banc:?}/fautes"
    exit $code
fi
partie "$cible/release/examples/vol_c1"
echo "RICOCHEY C1, rendu Mac, lecture de la partie : $(cat "$banc/partie/valeurs") identiques"
for s in "${scenarios[@]}"; do comparer "$s"; done
