#!/bin/bash
set -euo pipefail
umask 077
# Essai du paquet extrait. Aucun affichage, aucun périphérique audio.
[[ $# == 2 ]] || { echo "Usage : $0 APPLICATION_C1 NOUVEAU_DOSSIER"; exit 2; }
app="$(cd "$1" && pwd -P)/Contents/MacOS/Ricochey"
codesign --verify --strict --deep "$1"
test "$(plutil -extract CFBundleIdentifier raw "$1/Contents/Info.plist")" = fr.estrasse.ricochey.voyage.c1
mkdir "$2"
cd "$2"
shasum -a 256 "$app" > executable.txt
mkdir prises
export RICOCHEY_QA_HORS_ECRAN=oui
recette(){
 local nom=$1
 shift
 if pgrep -x Ricochey >/dev/null; then echo "Session Ricochey active"; exit 10; fi
 env "$@" "$app" --essai > "$nom.log" 2>&1 || { cat "$nom.log" | tail -10; return 1; }
 tail -8 "$nom.log"
}
profil() {
 local rep
 rep="$(mktemp -d /tmp/ricochey-profil-ui.XXXXXX)"
 recette "$1" "RICOCHEY_QA_PROFIL=$rep/Profil.plist" "${@:2}"
 mv "$rep" "profil-$1"
}
profil campagne RICOCHEY_QA_CAMPAGNE=oui RICOCHEY_CAPTURES="$PWD/prises"
profil orientation RICOCHEY_QA_ORIENTATION=oui RICOCHEY_QA_VOYAGE_LONG=oui
recette collecte RICOCHEY_QA_POSE=dub-vol RICOCHEY_QA_MIRAGE_AGE=0
recette demo RICOCHEY_QA_CHOIX_VOL=demo RICOCHEY_QA_DEMO_ENTREE=clavier RICOCHEY_QA_DEMO_COMPLETE=oui

grep -q 'SAS 2 tick=2215 vies=5 score=214' campagne.log
grep -q 'FIN tick=3558' campagne.log
grep -q 'COLLECTE section=2 tick=4112' campagne.log
grep -q 'SAS 3 tick=4434 vies=5 score=532' campagne.log
grep -q 'PASS Voyage Metal' campagne.log
grep -q 'ORIENTATION NATIVE' orientation.log
grep -q 'VISION VOL' collecte.log
grep -q '21600 pas, secteur 13, retour au titre=1' demo.log
shasum -a 256 profil-campagne/*.sauve
