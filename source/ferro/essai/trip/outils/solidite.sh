#!/bin/bash
# solidite.sh [dossier] [étapes] : refait les preuves de la solidité, hors écran, sans fenêtre visible, sans son.
#   étapes (toutes par défaut) : regle touches pannes marches souple cachee lancement parties
#   regle     : tests/Trip.cpp et tests/Souplesse.cpp
#   touches   : les contrôles des entrées, avec pause en envol, premier plan perdu, vue qui change de taille
#   pannes    : une image sur deux perdue pendant 60 s par trip, photos comparées ; puis toutes perdues
#   marches   : la même scène au plafond, à mi-chemin et au plancher, entière et en détail à 100 %
#   souple    : retards avec et sans image souple, Mac 1, 1,5, 2 et 3 fois plus lent (KS="1 2" pour choisir)
#   cachee    : le vrai chemin du jeu dans une fenêtre jamais montrée, 60 s par trip
#   lancement : premier lancement, avec une copie au nom d'une autre application : le cache du jeu n'est pas touché
#   parties   : dix minutes par trip, normal et Confort, comparées entre elles
# Usage : NOM=<dossier de sortie> C=<copie> bash solidite.sh. SCENES="prisme dub enfer" ; VUE="1710 1107".
set -u
. "$(cd "$(dirname "$0")" && pwd)/env.sh"
outils
[ -x "$O/comparer" ] && [ ! "$S/outils/comparer.mm" -nt "$O/comparer" ] || xcrun clang++ -std=c++20 -O2 -fobjc-arc "$S/outils/comparer.mm" -framework Foundation -framework ImageIO -framework CoreGraphics -o "$O/comparer"
R=${1:-$T/photos/revue-4/$NOM}; ETAPES=${2:-regle touches pannes marches souple cachee lancement parties}
W=$T/tmp/$NOM-solidite; VUE=${VUE:-1710 1107}; SCENES=${SCENES:-prisme dub enfer}; STOP=$W/attendre
mkdir -p "$R" "$W"
# Une copie figée : reconstruire pendant l'essai n'y change rien.
rm -rf "${W:?}/${JEU:?}.app"; cp -Rp "$T/sortie/$NOM/$JEU.app" "$W/"; APP="$W/$JEU.app"; A="$APP/Contents/MacOS/$JEU"
veut() { case " $ETAPES " in *" $1 "*) return 0;; esac; return 1; }
joueur() { pgrep -f '^/Users/[^/]*/Downloads/(Ricochey[A-Za-z ]*|Trip)\.app/Contents/MacOS/' >/dev/null; }
attendreJoueur() { while joueur; do sleep 10; done; }
autres() { pgrep -f '^/Users/.*Trip\.app/Contents/MacOS/' | while read -r p; do ps -o command= -p "$p"; done | grep -v -c "$W/"; }
etat() { echo "$(date +%H:%M:%S), $(pmset -g batt | sed -n 's/.*from //p' | tr -d "'") $(pmset -g batt | tail -1 | grep -o '[0-9]*%'), charge$(uptime | sed 's/.*averages://'), hote_webgpu $(pgrep hote_webgpu | wc -l | tr -d ' '), autres rendus $(autres)"; }
# Le guetteur : pose le fichier d'attente tant que le Mac n'est pas calme (batterie, partie en cours, autre rendu). TRIP_ATTENDRE le lit.
guetter() { ( while :; do if pmset -g batt | grep -q 'AC Power' && ! pgrep hote_webgpu >/dev/null && ! joueur && [ "$(autres)" = 0 ]; then rm -f "$STOP"; else touch "$STOP"; fi; sleep .3; done ) & GUET=$!; }
finir() { [ -n "${GUET:-}" ] && kill "$GUET" 2>/dev/null; rm -f "$STOP"; }
trap finir EXIT

if veut regle; then
  { xcrun clang++ -std=c++20 -ffp-contract=off -O2 "$S/tests/Trip.cpp" "${SEMIS:-$T/sortie/$NOM/semis}/libsemis.a" -framework Foundation -framework AudioToolbox -o "$W/t-trip" && "$W/t-trip"
    xcrun clang++ -std=c++20 -O2 "$S/tests/Souplesse.cpp" "${SEMIS:-$T/sortie/$NOM/semis}/libsemis.a" -framework Foundation -framework AudioToolbox -o "$W/t-souplesse" && "$W/t-souplesse"; } > "$R/regle.txt" 2>&1
  grep "passe\|ÉCHEC" "$R/regle.txt"
fi
if veut touches; then
  attendreJoueur; rm -rf "${R:?}/touches"
  "$A" --photos "$R/touches" touches > "$R/touches.txt" 2>&1; echo "touches : code $?, $(grep -c ': oui$' "$R/touches.txt") contrôles bons, $(grep -c ': NON$' "$R/touches.txt") mauvais"
  $O/comparer "$R"/touches/*-envol-sans-pause.png "$R"/touches/*-envol-apres-pause.png | tee -a "$R/touches.txt"
fi
if veut pannes; then
  { echo "Une image sur deux finit comme une erreur de la carte graphique (TRIP_PANNE=2), et tout ce qui est gardé est abîmé."; echo "Chaque photo suit une panne ; elle est comparée à la même partie sans panne."
  for s in $SCENES; do
    rm -rf "$W/sans" "$W/avec"; attendreJoueur
    "$A" --photos "$W/sans" $s 60 3 $VUE --pilote debutant-souris > "$W/sans.txt" 2>&1; a=$?
    TRIP_PANNE=2 "$A" --photos "$W/avec" $s 60 3 $VUE --pilote debutant-souris > "$W/avec.txt" 2>&1; echo; echo "== $s : codes $a et $?"
    grep "^pannes" "$W/avec.txt"
    diff <(grep "^bilan\|^pilote" "$W/sans.txt" | sed 's/, [0-9.]* ms par image//') <(grep "^bilan\|^pilote" "$W/avec.txt" | sed 's/, [0-9.]* ms par image//') > /dev/null && echo "partie identique" || echo "partie DIFFÉRENTE"
    "$O/comparer" --dossiers "$W/sans" "$W/avec"
  done
  echo; echo "== Toutes les images perdues (TRIP_PANNE=1), hors écran puis sur le vrai chemin du jeu (fenêtre cachée)"
  TRIP_PANNE=1 "$A" --photos "$W/avec" prisme 60 60 640 360 2>&1 | grep "^Ricochey\|^arrêt"
  TRIP_PANNE=1 TRIP_CACHEE=30 "$A" 2>&1 | grep "^Ricochey\|cachée, vue"
  echo; echo "== Une image sur sept perdue sur le vrai chemin du jeu, 20 s"
  TRIP_PANNE=7 TRIP_CACHEE=20 TRIP_VUE="$VUE" TRIP_SCENARIO=prisme "$A" 2>&1 | grep "^fenêtre"; } > "$R/pannes.txt" 2>/dev/null
  grep "^==\|identique\|DIFF\|comparées\|arrêt" "$R/pannes.txt"; rm -rf "$W/sans" "$W/avec"
fi
if veut marches; then
  M=$W/marches; rm -rf "${M:?}"; mkdir -p "$M/d"; read -r L H <<< "$VUE"
  for m in 0 3 6; do attendreJoueur; TRIP_MARCHE=$m "$A" --poses "$M/$m" "prisme:3+h12,dub:3+h12,enfer:3+h12,astral+h12" $((2*L)) $((2*H)) > "$M/$m.txt" 2>&1; done
  i=0; e=""; d=""
  for o in "900 1300" "1300 700" "700 500" "600 1300"; do for m in 0 3 6; do f=$(ls "$M/$m/0$i"-*.png); sips -c 700 1140 --cropOffset $o "$f" --out "$M/d/$i-$m.png" > /dev/null; e="$e $f"; d="$d $M/d/$i-$m.png"; done; i=$((i+1)); done
  "$PL" "$R/planche-marches-ecran.png" 3 1140 $e; "$PL" "$R/planche-marches-detail-100.png" 3 1140 $d; rm -rf "${M:?}"; echo "marches : deux planches (plafond, mi-chemin, plancher)"
fi
if veut souple; then
  guetter; F=$R/image-souple.txt; echo "60 s de jeu par ligne, pilote débutant, vue de $VUE points. Images enchaînées, coût multiplié par k ; la partie attend quand un autre programme prend la carte." > "$F"
  for k in ${KS:-1 1.5 2 3}; do for s in $SCENES; do for souple in 1 0; do
    avant=$(etat); if [ $souple = 1 ]; then unset TRIP_SOUPLE; else export TRIP_SOUPLE=0; fi
    TRIP_ATTENDRE=$STOP TRIP_TEMPS=1 TRIP_CADENCE=60 TRIP_FREIN=$k "$A" --photos "$W/p" $s 60 100 $VUE --pilote debutant-souris > "$W/souple-$s-$k-$souple.txt" 2>&1; code=$?
    unset TRIP_SOUPLE; { echo "== $s, Mac $k fois plus lent, code $code"; echo "   $avant"; grep "^souple oui\|^souple non" "$W/souple-$s-$k-$souple.txt" | sed 's/^/   /'; } >> "$F"
  done; done; done; finir; echo "souple fait"
fi
if veut cachee; then
  F=$R/fenetre-cachee.txt; echo "Le vrai chemin du jeu, fenêtre jamais montrée, ${DUREE:-60} s par ligne, 60 images par seconde. L'heure d'affichage est calculée." > "$F"
  for s in $SCENES; do for souple in 1 0; do
    attendreJoueur; for i in $(seq 1 20); do ! pgrep hote_webgpu >/dev/null && [ "$(autres)" = 0 ] && break; sleep 3; done
    if [ $souple = 1 ]; then unset TRIP_SOUPLE; else export TRIP_SOUPLE=0; fi
    { echo "== $s, image souple : $souple"; echo "   $(etat)"; TRIP_CACHEE=${DUREE:-60} TRIP_VUE="$VUE" TRIP_SCENARIO=$s "$A" --pilote debutant-souris 2>/dev/null | grep "^fenêtre cachée" | sed 's/^/   /'; } >> "$F"; unset TRIP_SOUPLE
  done; done; echo "cachee fait"
fi
if veut lancement; then
  ID=fr.estrasse.mindball.essai-lancement; CACHE=$(getconf DARWIN_USER_CACHE_DIR)$ID; F=$R/premier-lancement-final.txt
  copie() { rm -rf "$W/$1"; mkdir -p "$W/$1"; cp -Rp "$APP" "$W/$1/"; /usr/libexec/PlistBuddy -c "Set :CFBundleIdentifier $ID" "$W/$1/$JEU.app/Contents/Info.plist"; codesign --force --sign - "$W/$1/$JEU.app" 2>/dev/null; }
  partir() { echo "$1 ($(etat))"; TRIP_TEMPS=1 TRIP_CACHEE=1 "$W/$2/$JEU.app/Contents/MacOS/$JEU" 2>/dev/null | grep "fenêtre noire"; }
  copie un; copie deux; rm -rf "${CACHE:?}"
  { partir "cache vide" un; partir "second lancement" un; partir "application déplacée" deux; } > "$F"; cat "$F"; rm -rf "${CACHE:?}" "$W/un" "$W/deux"
fi
if veut parties; then
  attendreJoueur
  jouer() { local s=$1 c=$2; [ $c = 1 ] && export TRIP_CONFORT=1; rm -rf "$W/partie-$c-$s"; "$A" --photos "$W/partie-$c-$s" $s 600 60 $VUE --pilote debutant-souris > "$W/partie-$c-$s.txt" 2>&1; echo "code $?" >> "$W/partie-$c-$s.txt"; }
  for c in 0 1; do for s in $SCENES; do jouer $s $c & done; wait; done
  net() { grep "^bilan\|^pilote" "$1" | sed -E 's/, [0-9.]+ ms par image//'; }
  { echo "Dix minutes par trip, vue de $VUE points, pilote débutant, normal puis Confort."
    for s in $SCENES; do for c in 0 1; do f=$W/partie-$c-$s.txt; echo; echo "== $s, $([ $c = 1 ] && echo Confort || echo normal) : $(tail -1 "$f"), $(grep -c '^Metal' "$f") erreur de la carte"; grep "^bilan\|^pilote\|^détail" "$f"; done
      diff <(net "$W/partie-0-$s.txt") <(net "$W/partie-1-$s.txt") > /dev/null && echo "règle : la partie en Confort est exactement la même" || echo "règle : parties DIFFÉRENTES"
      if [ -n "${TEMOIN:-}" ]; then # TEMOIN=<ancienne application> : même partie qu'avant, à une petite taille de même format
        read -r L H <<< "$VUE"; "$TEMOIN/Contents/MacOS/$(basename "$TEMOIN" .app)" --photos "$W/temoin" $s 600 600 $((L/3)) $((H/3)) --pilote debutant-souris > "$W/temoin-$s.txt" 2>&1
        diff <(net "$W/partie-0-$s.txt") <(net "$W/temoin-$s.txt") > /dev/null && echo "règle : exactement la même partie qu'avec l'ancienne version" || { echo "règle : DIFFÉRENTE de l'ancienne version"; net "$W/temoin-$s.txt"; }
      fi; done; } > "$R/parties-10-minutes.txt"
  grep "^==\|^règle" "$R/parties-10-minutes.txt"; rm -rf "$W"/partie-?-*/ "$W/temoin"
fi
