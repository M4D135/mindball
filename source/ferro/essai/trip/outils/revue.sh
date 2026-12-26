#!/bin/bash
# revue.sh [dossier de revue] [étapes] : refait la revue de l'essai, hors écran, sans fenêtre ni haut-parleur.
#   étapes (toutes par défaut) : photos cloisons reperes temoin lumiere temps son parties
#   photos  : une planche par scénario (prisme, dub, enfer), l'ouverture, le couloir astral,
#             les ratés, la pénombre et la fin, les panneaux de pause et de fin, les entrées
#   lumiere : écart de lumière d'une image à la suivante, films à 60 images par seconde
#   reperes : ce que dit le bord de l'ouverture (trois moments, la boule qui passe), la vitre aux cinq places
#   temoin  : les mêmes poses dans TEMOIN (une ancienne application) et dans celle-ci, comparées au pixel (temoin.txt) et côte à côte
#   eclairs : contrôle des éclairs, épilepsie photosensible (outils/eclairs.sh ; vingt minutes, seulement si on le demande)
#   La solidité (pannes, image souple, vrai chemin du jeu, premier lancement) a son script : outils/solidite.sh.
#   temps   : temps par image, par état du trip, pour la vue du plein écran (1710 x 1107 points)
#   cloisons: le bord de l'ouverture qui luit, la vitre qui s'efface au sommet, le panneau de fin en fondu, la boule d'Enfer,
#             puis les rafales contre une cloison (bancCloisons)
#   son     : une bande de 60 s par scénario (dure le temps réel : 5 minutes), avec ses chiffres
#   parties : dix minutes par pilote et par scénario, joueur absent, joueur qui fonce
# VUE : taille de la vue en points (« 1710 1107 » par défaut, le plein écran d'un MacBook ; la photo fait le double).
# NOM : nom du dossier de sortie (final par défaut). Environ quarante minutes en tout.
# Les temps se prennent image figée au plafond (TRIP_SOUPLE=0). Tant qu'une partie est en cours, la revue attend entre deux rendus.
set -u
. "$(cd "$(dirname "$0")" && pwd)/env.sh"
outils
R=${1:-$T/photos/revue-4}; ETAPES=${2:-photos cloisons reperes temoin lumiere temps son parties}
TEMOIN=${TEMOIN:-$T/sortie/temoin/$JEU.app}
attendreJoueur() { while pgrep -f '^/Users/[^/]*/Downloads/(Ricochey[A-Za-z ]*|Trip)\.app/Contents/MacOS/' > /dev/null; do sleep 10; done; }
poser() { attendreJoueur; "$A" --poses "$@"; }
read -r LARGEUR HAUTEUR <<< "${VUE:-1710 1107}"; VUE="$LARGEUR $HAUTEUR"
F=$T/tmp/$NOM-film
mkdir -p "$R/photos" "$R/son" "$F"
cd "$T" || exit 1
veut() { case " $ETAPES " in *" $1 "*) return 0;; esac; return 1; }
photo() { # nom, puis les arguments de --photos après le dossier
  local nom=$1; shift
  attendreJoueur; rm -rf "${R:?}/photos/${nom:?}"
  "$A" --photos "$R/photos/$nom" "$@" > "$R/photos/$nom.txt" 2>&1
  echo "$nom : code $?"
}
planche() { # sortie colonnes largeur dossier premier dernier
  ( cd "$R/photos/$4" && "$PL" "$R/$1" "$2" "$3" $(ls | grep -v -e pause -e '-fin' | sed -n "$5,$6p") )
}

if veut photos; then
  # Les trois scénarios, de la prise de l'objet au retour : une image par seconde.
  photo prisme prisme 36 1 $VUE --pilote debutant-souris
  photo dub dub 44 1 $VUE --pilote debutant-souris
  photo enfer enfer 40 1 $VUE --pilote debutant-souris
  planche planche-prisme.png 6 640 prisme 3 32
  planche planche-dub.png 7 548 dub 1 42
  planche planche-enfer.png 6 640 enfer 1 36
  # L'ouverture : quatre secondes, une image tous les quarts de seconde.
  TRIP_OUVERTURE=1 photo ouverture libre 4.5 0.25 $VUE --pilote debutant-souris
  planche planche-ouverture.png 6 640 ouverture 1 18
  # Pénombre et fin : le joueur qui rate tout (deux ratés, la fin, le panneau, puis il repart).
  TRIP_FUIT=1 photo fin libre 12 0.25 $VUE
  planche planche-penombre-fin.png 8 480 fin 1 48
  cp "$R/photos/fin/"*-fin.png "$R/panneau-fin.png" 2>/dev/null
  # Les ratés : dans un Prisme (le niveau monte et redescend), puis un raté en Enfer (noir, la Chose).
  photo rates rates 60 2 $VUE --pilote debutant-souris
  TRIP_RATE=4 photo rate-enfer enfer 16.5 0.25 $VUE
  ( cd "$R/photos" && "$PL" "$R/planche-rates.png" 6 640 $(ls rates | grep -v pause | sed -n 3,20p | sed 's|^|rates/|') \
      $(ls rate-enfer | grep -v pause | sed -n 49,66p | sed 's|^|rate-enfer/|') )
  cp "$R/photos/rates/"*-pause.png "$R/panneau-pause.png" 2>/dev/null
  # Le couloir astral : le niveau 0, dans quatre sections, puis en pénombre et en Confort.
  rm -rf "${R:?}/photos/astral"
  for s in 1 3 6 9; do
    TRIP_SECTION=$s poser "$R/photos/astral/s$s" "astral,penombre" 1884 1220 > "$R/photos/astral-s$s.txt" 2>&1
  done
  TRIP_SECTION=3 poser "$R/photos/astral/confort" "astral+confort,sortie:0.5+confort,fin:0.5+confort,enfer:3+confort+h12,prisme:3+confort,dub:3+confort" 1884 1220 > "$R/photos/astral-confort.txt" 2>&1
  ( cd "$R/photos/astral" && "$PL" "$R/planche-couloir-astral.png" 4 960 s1/00-*.png s3/00-*.png s6/00-*.png s9/00-*.png s1/01-*.png s3/01-*.png s6/01-*.png s9/01-*.png )
  ( cd "$R/photos/astral/confort" && "$PL" "$R/planche-confort.png" 3 960 *.png )
  # Les entrées du joueur, envoyées aux vraies méthodes du clavier et de la souris.
  rm -rf "${R:?}/photos/touches"
  "$A" --photos "$R/photos/touches" touches > "$R/touches.txt" 2>&1; echo "touches : code $?"
fi

if veut cloisons; then
  C2=$R/photos/cloisons
  rm -rf "${R:?}/photos/cloisons"; mkdir -p "$C2"
  # Arrêté devant une cloison, la vitre à côté : le même instant dans chaque trip, puis en vraie partie (un quart de seconde).
  TRIP_PILOTE=debutant-souris TRIP_FONCE=1 TRIP_SECTION=3 TRIP_POSES_AVANCE=475 poser "$C2/bord" \
    "astral+h12,penombre+h12,prisme:1+h12,prisme:4+h12,dub:1+h12,dub:4+h12,enfer:1+h12,enfer:4+h12,prisme:3+confort" 1884 1220 > "$C2/bord.txt" 2>&1
  ( cd "$C2/bord" && "$PL" "$R/planche-bord-qui-luit.png" 3 960 *.png )
  # Le début et la fin d'un sommet : la vitre s'efface en 0,6 s, elle est revenue à 1,65 s du retour.
  for g in prisme dub enfer; do
    case $g in prisme) d="0125 0375 0563 0750 1000";; dub) d="0100 0300 0450 0600 0800";; enfer) d="0111 0333 0500 0667 0889";; esac
    L=""; for x in $d; do L="$L$g:envol:0.${x}+h12,"; done
    for x in 0.1 0.25 0.35 0.45 0.55; do L="$L$g:retour:$x+h12,"; done
    poser "$C2/vitre-$g" "${L%,}" 1884 1220 > "$C2/vitre-$g.txt" 2>&1
  done
  "$PL" "$R/planche-vitre-au-sommet.png" 5 640 "$C2"/vitre-prisme/*.png "$C2"/vitre-dub/*.png "$C2"/vitre-enfer/*.png
  # Le panneau de fin, une image sur deux (1/30 s).
  TRIP_FONDU_FIN=1 TRIP_FUIT=1 "$A" --photos "$C2/fin" libre 10 100 $VUE > "$C2/fin.txt" 2>&1
  "$PL" "$R/planche-panneau-fin.png" 5 640 "$C2"/fin/*-fondu-0[02468].png "$C2"/fin/*-fondu-1[02468].png
  # La boule lanterne.
  poser "$C2/boule" "enfer:1+h12,enfer:3+h12,enfer:4+h12,enfer:3+confort" 3420 2214 > "$C2/boule.txt" 2>&1
  for f in "$C2"/boule/0*.png; do sips -c 420 560 --cropOffset 900 1600 "$f" --out "$C2/boule/c-$(basename "$f")" > /dev/null 2>&1; done
  "$PL" "$R/planche-boule-enfer.png" 2 960 "$C2"/boule/c-*.png
  { echo "Rafales contre une cloison : dix parties de trois minutes par pilote, « avancer » gardé (100 %) ou une fois sur deux (50 %)."; echo; bancCloisons; } > "$R/rafales.txt" 2>&1
  echo "cloisons faites"
fi

if veut reperes; then
  C3=$R/photos/reperes; rm -rf "${C3:?}"; mkdir -p "$C3"
  LR="astral+h12,penombre+h12,prisme:2+h12,prisme:4+h12,dub:2+h12,dub:4+h12,enfer:2+h12,enfer:4+h12,astral+confort+h12,prisme:3+confort"
  # Devant la même cloison : la vitre à côté (chaud), la vitre en face et la boule en chemin (froid), la boule passe.
  TRIP_PILOTE=debutant-souris TRIP_FONCE=1 TRIP_SECTION=3 TRIP_POSES_AVANCE=475 poser "$C3/chaud" "$LR" 1884 1220 > "$C3/chaud.txt" 2>&1
  for a in 758 766 772 780 788 796 806; do
    TRIP_PILOTE=habitue-souris TRIP_FONCE=1 TRIP_SECTION=3 TRIP_POSES_AVANCE=$a poser "$C3/passe-$a" "$LR" 1884 1220 > "$C3/passe-$a.txt" 2>&1
  done
  "$PL" "$R/planche-trois-moments.png" 6 640 $(for k in 00 01 02 03 04 05 06 07 08 09; do for d in chaud passe-758 passe-780; do ls "$C3/$d/$k"-*.png; done; done)
  "$PL" "$R/planche-la-boule-passe.png" 7 548 $(for k in 00 03 05 07 09; do ls "$C3"/passe-*/$k-*.png; done)
  # La vitre dans les quatre coins et au centre : ses quatre côtés se voient partout.
  i=0; for x in "-1,-1" "1,-1" "0,0" "-1,1" "1,1"; do i=$((i+1))
    TRIP_SECTION=3 TRIP_VITRE=$x,1.7 TRIP_POSES_AVANCE=105 poser "$C3/place-$i" "prisme:2+h12,prisme:4+h12,dub:4+h12,enfer:1+h12+z150,enfer:3+h12+z150,enfer:4+h12+z150" 1884 1220 > "$C3/place-$i.txt" 2>&1
  done
  "$PL" "$R/planche-vitre-cinq-places.png" 5 640 $(for k in 00 01 02 03 04 05; do ls "$C3"/place-*/$k-*.png; done)
  echo "reperes faits"
fi

if veut temoin; then
  [ -x "$O/comparer" ] && [ ! "$S/outils/comparer.mm" -nt "$O/comparer" ] || xcrun clang++ -std=c++20 -O2 -fobjc-arc "$S/outils/comparer.mm" -framework Foundation -framework ImageIO -framework CoreGraphics -o "$O/comparer"
  C4=$R/photos/temoin; rm -rf "${C4:?}"; mkdir -p "$C4"; AVANT="$TEMOIN/Contents/MacOS/$(basename "$TEMOIN" .app)"
  LT="astral+h12,penombre+h12,sortie:0.35,sortie:0.7,fin:0.35,fin:0.55,fin:0.75"
  for g in prisme dub enfer; do for k in 1 2 3 4; do LT="$LT,$g:$k+h12"; done; for k in 0.02 0.1 0.2 0.4 0.8; do LT="$LT,$g:envol:$k+h12"; done; LT="$LT,$g:retour:0.3+h12,$g:retour:0.6+h12"; done
  LT="$LT,enfer:rate:0.75,astral+confort,prisme:3+confort,dub:3+confort,enfer:3+confort+h12"
  attendreJoueur; "$AVANT" --poses "$C4/avant" "$LT" 1884 1220 > "$C4/avant.txt" 2>&1; poser "$C4/apres" "$LT" 1884 1220 > "$C4/apres.txt" 2>&1
  { echo "Mêmes poses, même instant : version livrée le 23 décembre au soir (commit 3412142) contre celle-ci. Écart sur 255."; echo
    for f in "$C4"/avant/*.png; do n=$(basename "$f"); printf '%-34s ' "${n%.png}"; "$O/comparer" "$f" "$C4/apres/$n"; done; } > "$R/temoin.txt" 2>&1
  echo "temoin fait"
fi

if veut lumiere; then
  # 3 600 petites images par scénario, puis l'écart de lumière d'une image à la suivante.
  film() { # nom, puis les arguments
    local nom=$1; shift
    rm -rf "${F:?}/${nom:?}"
    "$A" --photos "$F/$nom" "$@" 0.0167 320 180 > "$F/$nom.txt" 2>&1
    ( cd "$F/$nom" && { echo "== $nom : une image par 1/60 s (640 x 360 pixels), dans l'ordre du temps"
        "$O/mesurer" --film $(ls | grep '^[0-9]' | grep -v -e pause -e '-fin' | sort -n); echo; } > "$F/$nom.lumiere.txt" 2>&1 )
    echo "film $nom fait"
  }
  film prisme prisme 60 --pilote debutant-souris
  film dub dub 60 --pilote debutant-souris
  film enfer enfer 60 --pilote debutant-souris
  TRIP_RATE=4 film enfer-avec-rates enfer 30
  TRIP_OUVERTURE=1 TRIP_FUIT=1 film ouverture-penombre-fin libre 14
  cat "$F"/prisme.lumiere.txt "$F"/dub.lumiere.txt "$F"/enfer.lumiere.txt "$F"/enfer-avec-rates.lumiere.txt "$F"/ouverture-penombre-fin.lumiere.txt > "$R/lumiere.txt"
  rm -rf "${F:?}" # des gigaoctets d'images qui se refont
fi

if veut eclairs; then
  bash "$S/outils/eclairs.sh" "$R/eclairs-apres"; echo "eclairs : code $? (3 : au moins un film dépasse trois éclairs par seconde)"
fi

if veut temps; then
  { echo "Temps par image, hors écran, vue de $LARGEUR x $HAUTEUR points (l'image du jeu et l'écran sont écrits à chaque ligne « détail »), 60 s par scénario, pilote debutant-souris."
    echo "« processeur » : du début de l'image à la fin de la préparation de la scène ; « carte » : le temps de la carte graphique."
    echo "Une ligne « temps » par état du trip : médiane, 95 % des images, pire image. Charge du Mac : $(uptime | sed 's/.*load averages: //')"; echo; } > "$R/temps.txt"
  export TRIP_SOUPLE=0 # l'image figée au plafond : les temps se comparent d'une version à l'autre
  for s in prisme dub enfer libre; do
    attendreJoueur; rm -rf "${T:?}/tmp/${NOM:?}-temps"
    "$A" --photos "$T/tmp/$NOM-temps" $s 60 60 $VUE --pilote debutant-souris 2>&1 | grep -v "^$" >> "$R/temps.txt"; echo >> "$R/temps.txt"
    echo "temps $s fait"
  done
  rm -rf "${T:?}/tmp/${NOM:?}-temps"
  TRIP_OUVERTURE=1 TRIP_FUIT=1 "$A" --photos "$T/tmp/$NOM-temps" libre 30 30 $VUE 2>&1 | grep "^temps" >> "$R/temps.txt"
  # Plus loin dans le couloir, là où les ouvertures bougent : cinq cloisons à retailler.
  for k in 6 9; do for s in prisme dub enfer; do
    { echo; echo "Départ à la section $k, $s"; TRIP_SECTION=$k "$A" --photos "$T/tmp/$NOM-temps" $s 60 60 $VUE --pilote debutant-souris 2>&1 | grep "^temps"; } >> "$R/temps.txt"
  done; done
  # À la cadence de l'écran : la carte graphique baisse alors sa vitesse et finit juste à temps ; ces temps ne disent pas ce que l'image coûte.
  for k in 1 6; do
    { echo; echo "Une image tous les 1/60 s (TRIP_CADENCE=60), enfer, départ à la section $k"; TRIP_CADENCE=60 TRIP_SECTION=$k "$A" --photos "$T/tmp/$NOM-temps" enfer 40 60 $VUE --pilote debutant-souris 2>&1 | grep "^temps\|^cadence"; } >> "$R/temps.txt"
  done
  rm -rf "${T:?}/tmp/${NOM:?}-temps"; unset TRIP_SOUPLE
fi

if veut son; then
  # Le son du jeu, mixé vers un fichier (jamais vers les haut-parleurs). Les quatre en même temps.
  for s in prisme dub enfer; do
    "$A" --bande "$R/son/$s-60s.wav" $s 60 --pilote debutant-souris > "$R/son/$s.txt" 2>&1 &
  done
  TRIP_OUVERTURE=1 TRIP_FUIT=1 "$A" --bande "$R/son/ouverture-penombre-fin-30s.wav" libre 30 > "$R/son/ouverture-penombre-fin.txt" 2>&1 &
  wait
  { echo "Son de l'application, mixé vers un fichier, réglages par défaut. Pour chaque bande : son journal (états du trip),"
    echo "puis crête, niveau moyen et énergie par bande de fréquences, par tranches de 5 s."; echo
    for s in prisme dub enfer ouverture-penombre-fin; do
      echo "==================== $s"; grep -v "^$" "$R/son/$s.txt"
      "$O/mesurer-son" "$R/son/$s-"*.wav 5; echo
    done; } > "$R/son.txt"
  echo "son fait"
fi

if veut parties; then
  P=$R/parties-10-minutes.txt
  { echo "Parties jouées sans image ni son (--bilan). Dix minutes par pilote et par scénario ; « parties » compte les fins."; echo; } > "$P"
  for s in libre prisme dub enfer rates; do for p in parfait debutant-souris habitue-souris; do
    "$A" --bilan $s 600 --pilote $p 2>&1 | grep "^bilan\|^pilote" >> "$P"; echo >> "$P"
  done; done
  { echo "== Joueur absent (la vitre reste dans un coin), dix minutes"; TRIP_ABSENT=1 "$A" --bilan libre 600 2>&1 | grep "^bilan\|^pilote"; echo
    echo "== Joueur qui garde toujours « avancer », trente minutes par pilote (TRIP_TRACE=8 : une ligne « trace » quand la boule tarde plus de 8 s)"
    for p in parfait debutant-souris habitue-souris; do TRIP_TRACE=8 TRIP_FONCE=1 "$A" --bilan libre 1800 --pilote $p 2>&1 | grep "^bilan\|^pilote\|^parcours\|^trace"; echo; done; } >> "$P"
  echo "parties faites"
fi
echo fini
