#!/bin/bash
# filmer.sh <dossier des films> <nom>... : films de 60 images par seconde pour le contrôle des éclairs, hors écran.
#   Noms : prisme dub enfer enfer-rates rates ouverture-penombre-fin ; avec -confort à la fin, le même en Confort ;
#   avec -musique, le même avec la vraie musique, mixée en silence et jetée (TRIP_FILM_MUSIQUE=1) ; avec -plein,
#   à la taille du plein écran (mettre DUREE : une image pèse 5 Mo) ; avec -habitue, une main plus rapide que celle du débutant ;
#   avec -s6 ou -s11, départ à cette section ; avec -secoue3 ou -secoue4, une main qui secoue la vitre, trois ou quatre
#   aller-retour par seconde ; avec -sans, sans le garde-fou (Garde.metal). Les suffixes se cumulent : prisme-habitue-confort.
#   Avec -l2, le troisième lieu de ce trip ; avec -d1, son deuxième délire ; avec -c3, la quatrième scène de départ ;
#   avec -b14, cette trouvaille tout du long (bonus::Loot : 12 le coton, 13 la boule à facettes, 14 l'arc-en-ciel).
#   matin : une nuit d'un seul trip, filmée au petit jour ; gardien4 : ce gardien, au sommet (gardien8-enfer, gardien0-dub) ;
#   salle11 : le duel de l'automate dans la salle d'arcade. DES règle la première seconde filmée.
# GARDER=1 : de vraies images PNG, qu'on peut ouvrir ; sinon capture.mm les écrit douze fois plus vite, et seul mesurer sait les lire.
# DUREE : secondes de jeu, pour un essai plus court. Toutes les parties commencent au même instant et se rejouent à l'identique.
# Images de 1024 x 662 pixels (vue de 512 x 331 points), au rapport du plein écran d'un MacBook.
# APP : application à filmer (par défaut $A de env.sh). Un film fini laisse <nom>.fait ; on ne le refait pas.
set -u
. "$(cd "$(dirname "$0")" && pwd)/env.sh"
export CFFIXED_USER_HOME=${MAISON:-$T/domicile/eclairs}; mkdir -p "$CFFIXED_USER_HOME"
APP=${APP:-$A}; F=$1; shift; mkdir -p "$F"
libre() { while pgrep -f '^/Users/[^/]*/Downloads/(Mindball|Ricochey)[A-Za-z ]*\.app/Contents/MacOS/' > /dev/null; do sleep 10; done; } # une partie est en cours : on attend
for nom in "$@"; do
  [[ $nom =~ ^[a-z0-9]+(-[a-z0-9]+)*$ ]] || { echo "Nom de film invalide" >&2; exit 2; }
  [ -f "$F/$nom.fait" ] && continue
  for essai in 1 2 3; do
    libre
    rm -rf "${F:?}/${nom:?}"
    ( export TRIP_FILM_CONTINU=1
      case $nom in *-confort*) export TRIP_CONFORT=1;; esac
      case $nom in *-musique*) export TRIP_FILM_MUSIQUE=1;; esac
      V="${VUE:-512 331}"; case $nom in *-plein*) V="1710 1107";; esac
      P="--pilote debutant-souris"
      case $nom in *-s6*) export TRIP_SECTION=6;; *-s11*) export TRIP_SECTION=11;; esac
      case $nom in *-secoue3*) export TRIP_SECOUE=3;; *-secoue4*) export TRIP_SECOUE=4;; esac
      case $nom in *-sans*) export TRIP_ANTI_ECLAIRS=non;; esac
      case $nom in *-l[0-9]*) l=${nom##*-l}; export TRIP_LIEU=${l%%-*};; esac # le lieu : prisme-l2 est la forêt de champignons
      case $nom in *-d[0-9]*) d=${nom##*-d}; export TRIP_PERCEPTION_DELIRE=${d%%-*};; esac
      case $nom in *-b[0-9]*) export TRIP_BUTIN=$(expr "$nom" : '.*-b\([0-9]*\)');; esac
      case $nom in *-c[0-9]*) export TRIP_SCENE=$(expr "$nom" : '.*-c\([0-9]\)');; esac
      case $nom in *-enfer*) g=enfer;; *-dub*) g=dub;; *) g=prisme;; esac
      case $nom in
        matin*) export TRIP_NUIT=1 TRIP_RESTE=14 TRIP_PHOTO_DES=${DES:-154}; s="prisme 192"; P=""
          # Le même pilote atteint l'aube à 199,38 s en Confort (179,13 s sinon).
          case $nom in *-confort*) s="prisme 218";; esac;;
        gardien*) k=${nom#gardien}; export TRIP_GARDIEN=${k%%-*} TRIP_PHOTO_DES=${DES:-114}; s="$g 156"; P="";;
        salle*) k=${nom#salle}; export TRIP_SALLE=${k%%-*} TRIP_JETON=non TRIP_PHOTO_DES=${DES:-23}; s="$g 73"; P=""
          case "$TRIP_SALLE" in 17) s="$g 108";; 16) s="$g 83";; 11) s="$g 55";; esac;;
        prisme*) s="prisme 60";; dub*) s="dub 60";; enfer-rates*) export TRIP_RATE=4; s="enfer 30"; P="";; enfer*) s="enfer 60";;
        rates*) s="rates 60";; ouverture*) export TRIP_FONDU_FIN=1 TRIP_OUVERTURE=1 TRIP_FUIT=1; s="libre 14"; P="";;
        *) echo "nom inconnu : $nom"; exit 9;; esac
      case $nom in *-habitue*) P="--pilote habitue-souris";; esac
      [ -n "${DUREE:-}" ] && s="${s% *} $DUREE"
      unset TRIP_FILM_CASES
      [ -z "${GARDER:-}" ] && [ -x "$O/capture.dylib" ] && export DYLD_INSERT_LIBRARIES="$O/capture.dylib" # les mêmes points, écrits plus vite (capture.mm)
      if [ "${CASES:-}" = 1 ]; then
        [[ -z "${GARDER:-}" && "$V" = '512 331' && -x "$O/capture.dylib" ]] || { echo "CASES=1 demande une vue de 512 × 331, capture.dylib et GARDER désactivé." >&2; exit 2; }
        export TRIP_FILM_CASES=1
      fi
      "$APP" --photos "$F/$nom" $s 0.0167 $V $P > "$F/$nom.journal" 2>&1 )
    code=$?; echo "$(date +%T) $nom essai $essai : code $code, $(ls "$F/$nom" | wc -l | tr -d ' ') images"
    [ $code = 0 ] && { touch "$F/$nom.fait"; break; }
  done
done
