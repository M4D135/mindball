#!/bin/bash
# Précontrôle du canal direct sur une copie de travail. Ne signe pas pour
# diffusion, ne démarre pas le jeu et ne modifie pas le profil utilisateur.
set -euo pipefail
umask 077
f="$(cd "$(dirname "$0")/.." && pwd)"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
/bin/bash "$f/tests/CanauxMac.sh"
construire(){
    env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin HOME="$HOME" LANG=en_US.UTF-8 \
        RICOCHEY_VOYAGE_DIRECT=1 "$@" /bin/bash "$f/construire.sh" "$d/direct"
}
for option in RICOCHEY_QA=1 RICOCHEY_CANDIDAT_VOYAGE=1 RICOCHEY_VIRAGES_LOCAL=1 RICOCHEY_VOYAGE_VIRAGE=1 RICOCHEY_DISTRIBUTION=store-preflight; do
    rc=0
    construire "$option" > "$d/rejet" 2>&1 || rc=$?
    test "$rc" = 2
    grep -q '^Voyage direct est incompatible' "$d/rejet"
    test ! -e "$d/direct"
    echo "OK refus de $option"
done
construire
app="$d/direct/Ricochey.app"
exe="$app/Contents/MacOS/Ricochey"
test "$(plutil -extract CFBundleIdentifier raw "$app/Contents/Info.plist")" = fr.estrasse.ricochey.ferro
codesign --verify --deep --strict "$app"
nm "$exe" > "$d/symboles"
strings "$exe" > "$d/chaines"
for motif in viragevoyage.*avancer optiquevirage.*cadre Partie.*debutVirageVoyage miseajour.*ouvrir; do
    grep -q "$motif" "$d/symboles"
done
for motif in 'Profil.plist' 'Ricochey FERRO' 'CHECK FOR UPDATES' 'Voyage-Prisme-Loot3.sauve' 'browser_download_url'; do
    grep -Fq "$motif" "$d/chaines"
done
if grep -Eq 'RICOCHEY_QA_|VOYAGE C1|Ricochey-Voyage-(C1|Local)|Profil temporaire' "$d/chaines"; then
    echo "Une entrée d’essai reste dans le binaire direct." >&2; exit 1
fi
echo "OK virage et projection, reprise V3, mise à jour directe, absence des options QA"
rc=0
/bin/bash "$f/verifier-distribution-mac.sh" "$app" > "$d/distribution" 2>&1 || rc=$?
test "$rc" = 3
grep -q 'Signature Developer ID Application requise' "$d/distribution"
/bin/bash "$f/tests/MiseAJour.sh" "$app"
