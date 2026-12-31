#!/bin/bash
# Menus et tableau de bord Mac de l'état A (palier A) : Menu.mm d'origine,
# sans rien de Rust, contre ricochey-natif. Chaque vue est dessinée hors
# écran par les deux côtés ; zones, état du menu, pixels BGRA, clics et
# appuis sont comparés octet par octet. S'exécute seul après env.sh.
# GRAINE et TAILLE changent les entrées, SCENARIOS en choisit une partie.
# COUVERTURE=1 mesure en plus la part de l'original exécutée ; FAUTES=1 essaie
# des erreurs volontaires ; IMAGES=dossier garde les vues des deux côtés.
set -eu
set -o pipefail
: "${REF_FERRO:?charger env.sh}" "${REF_CRONUS:?}"
ici="$(cd "$(dirname "$0")" && pwd)"
lot="${LOT:?charger env.sh}"
dest=$(mktemp -d "${TMPDIR:-/tmp}/menu-mac-a.XXXXXX")
trap 'rm -rf "${dest:?}"' EXIT
graine=${GRAINE:-20261223} taille=${TAILLE:-1}
read -ra scenarios <<<"${SCENARIOS:-outils titre carte options vol voyage toiles limites infinis}"
# Témoin A extrait par git archive, jamais modifié.
bash "$ici/rico-final/preparer.sh" A mac "$lot/a-mac-temoin"
f="$lot/a-mac-temoin/source/ferro"
minimum=15.0 # celui de construire.sh
# Le client Mac de l'état A et ses outils d'atelier : OPTIONS_BANCS de
# controles/rico-final/etats.txt.
drapeaux=(-DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1 -DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0)
temoin() { # exécutable, options de compilation
    local p=$1
    shift
    # Niveaux.cpp inclut les tables que son propre script produit.
    python3 -B "$f/niveaux.py" "$p.gen" >/dev/null
    xcrun clang++ -std=c++20 -O2 -ffp-contract=off -fobjc-arc -fno-access-control -mmacosx-version-min=$minimum \
        "${drapeaux[@]}" -I"$p.gen" -I"$f" -I"$f/heritage/moteur/Public" "$ici/menu-mac-a.mm" \
        "$f"/{Partie,Simulation,Niveaux,Progression}.cpp "$f/Sauvegarde.mm" \
        "$f/heritage/moteur/Private/"Ricochey{AutoPilotBrain,ModeCatalog,UserSettings}.cpp "$@" \
        -framework Cocoa -framework CoreGraphics -framework CoreText -framework ImageIO -framework Metal -o "$p"
}
temoin "$dest/temoin" & compilation=$!
# Même version minimale de macOS que l'original : CoreGraphics et CoreText en tiennent compte.
(cd "$ici/.." && lourd cargo rustc -q --release --locked -p ricochey-natif --example menu_mac_a -- \
    -C link-arg=-mmacosx-version-min=$minimum)
wait $compilation
rust="${CARGO_TARGET_DIR:-$ici/../target}/release/examples/menu_mac_a"
version() { xcrun vtool -show-build "$1" | awk '$1=="minos"||$1=="sdk"{printf "%s %s ",$1,$2}'; }
test "$(version "$dest/temoin")" = "$(version "$rust")"

# Trois façons de lancer le client : dans son paquet d'application, avec la
# pose du pont et la plaque de version ; nu, sans ressource ; dans un paquet
# dont le numéro de build n'est pas un texte.
installer() { # exécutable, nom
    local variante app
    for variante in paquet partiel; do
        app="$dest/$variante/$2.app/Contents"
        mkdir -p "$app/MacOS" "$app/Resources"
        cp -c "$1" "$app/MacOS/banc"
        cp -c "$f/ressources/Pont-R01.jpg" "$app/Resources/"
        build='<string>54</string>'
        if [ $variante = partiel ]; then build='<integer>54</integer>'; fi
        cat >"$app/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>banc</string>
<key>CFBundleIdentifier</key><string>fr.estrasse.ricochey.banc-menu</string>
<key>CFBundleName</key><string>Banc</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.1.9</string>
<key>CFBundleVersion</key>$build
</dict></plist>
PLIST
    done
    mkdir -p "$dest/nu/$2"
    cp -c "$1" "$dest/nu/$2/banc"
}
lanceur() { # variante, nom
    if [ "$1" = nu ]; then echo "$dest/nu/$2/banc"; else echo "$dest/$1/$2.app/Contents/MacOS/banc"; fi
}
installer "$dest/temoin" c
installer "$rust" r
# Les flux passent par des tubes, sans toucher le disque. « cmp » y lit octet
# par octet, à quelques mégaoctets par seconde : cette comparaison par blocs
# rend le même verdict et la place du premier écart.
egaux() {
    python3 -c '
import sys
a, b = (open(p, "rb") for p in sys.argv[1:3])
lus = 0
while True:
    x, y = a.read(1 << 22), b.read(1 << 22)
    if x != y:
        commun = min(len(x), len(y))
        i = next((i for i in range(commun) if x[i] != y[i]), commun)
        print(lus + i + 1)
        sys.exit(1)
    if not x:
        break
    lus += len(x)
' "$1" "$2"
}
comparer() { # variante, scénario
    local d="$dest/$1-$2" a b
    mkdir "$d"
    mkfifo "$d/c.flux" "$d/r.flux"
    if [ -n "${IMAGES:-}" ]; then mkdir -p "$IMAGES/$1-$2/c" "$IMAGES/$1-$2/r"; fi
    MENU_IMAGES=${IMAGES:+$IMAGES/$1-$2/c} "$(lanceur "$1" c)" "$d/c.flux" "$graine" "$taille" "$2" \
        >"$d/c.journal" 2>"$d/valeurs" & a=$!
    MENU_IMAGES=${IMAGES:+$IMAGES/$1-$2/r} "$(lanceur "$1" r)" "$d/r.flux" "$graine" "$taille" "$2" \
        >"$d/r.journal" 2>"$d/r.valeurs" & b=$!
    local place
    if ! place=$(egaux "$d/c.flux" "$d/r.flux"); then
        # La vue où tombe l'écart : la dernière annoncée avant cette place du flux.
        wait $a $b || true
        echo "$1 $2 : premier écart à l'octet $place, dans la vue « $(awk -v n="$place" '$2 < n { l = $0 } END { print l }' "$d/c.journal") » (numéro, place, nom)" >&2
        cp "$d/c.journal" "${SORTIES:-$dest}/menu-mac-ecart.journal" 2>/dev/null || true
        exit 1
    fi
    wait $a
    wait $b
    cmp "$d/c.journal" "$d/r.journal"
    echo "RICOCHEY A, menus Mac, $1, graine $graine, taille $taille, $2 : $(tail -1 "$d/valeurs") identiques"
}
for s in "${scenarios[@]}"; do comparer paquet "$s"; done
# Seul l'accueil lit le paquet.
for s in "${scenarios[@]}"; do
    case $s in titre | toiles)
        comparer nu "$s"
        comparer partiel "$s"
        ;;
    esac
done
if [ "${FAUTES:-0}" = 1 ]; then python3 "$ici/fautes-fin-rico-client-mac.py" "$dest"; fi
if [ "${COUVERTURE:-0}" = 1 ]; then
    temoin "$dest/couverture" -fprofile-instr-generate -fcoverage-mapping
    installer "$dest/couverture" k
    profils=()
    for variante in paquet nu partiel; do
        for s in "${scenarios[@]}"; do
            if [ $variante != paquet ] && [ "$s" != titre ] && [ "$s" != toiles ]; then continue; fi
            profils+=("$dest/profil-$variante-$s")
            LLVM_PROFILE_FILE="${profils[${#profils[@]} - 1]}" "$(lanceur $variante k)" /dev/null "$graine" "$taille" "$s" \
                >/dev/null 2>&1
        done
    done
    xcrun llvm-profdata merge "${profils[@]}" -o "$dest/fusion"
    vu=("$dest/couverture" "-instr-profile=$dest/fusion")
    fichiers=("$f"/{Menu.mm,Menu.hpp,ConsigneVoyage.hpp,VerreUI.hpp,moteur/Toile.hpp,FormatFenetre.hpp})
    xcrun llvm-cov report "${vu[@]}" "${fichiers[@]}" | tee "${SORTIES:-$dest}/menu-mac-couverture.txt"
    xcrun llvm-cov show "${vu[@]}" -show-branches=count "${fichiers[@]}" >"${SORTIES:-$dest}/menu-mac-lignes.txt"
fi
