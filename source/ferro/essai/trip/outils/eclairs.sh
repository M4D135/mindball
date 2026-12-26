#!/bin/bash
# eclairs.sh [dossier de sortie] [noms de films] : contrôle des éclairs (WCAG 2.3.1), hors écran, sans fenêtre ni haut-parleur.
#   Filme à 60 images par seconde, mesure (outils/eclairs.hpp dit la règle), écrit <sortie>/eclairs.txt et <sortie>/moments/*.png.
#   Sans noms : les six parties avec la musique, les mêmes en Confort, puis la main rapide et la souris secouée là où elles
#   dépassaient avant le garde-fou. Compter une demi-heure, quatre films à la fois
#   (ENSEMBLE=n), et 20 Go de place, rendus à la fin.
#   GARDER=1 garde les films. F : dossier des films. FILM : application à filmer (celle de env.sh par défaut).
# Code 3 si un film dépasse trois éclairs par seconde.
set -u
ici=$(cd "$(dirname "$0")" && pwd); . "$ici/env.sh"; outils
R=${1:-$T/photos/revue-4/eclairs-apres}; shift 2>/dev/null
F=${F:-$T/tmp/eclairs/films}; FILM=${FILM:-$A}
noms=("$@"); [ ${#noms[@]} = 0 ] && noms=(prisme-musique dub-musique enfer-musique enfer-rates-musique rates-musique ouverture-penombre-fin-musique
  prisme-confort dub-confort enfer-confort enfer-rates-confort rates-confort ouverture-penombre-fin-confort
  prisme-habitue prisme-habitue-s11 dub-habitue dub-habitue-s6 enfer-habitue-s6 enfer-habitue-s11
  ouverture-penombre-fin-secoue4 prisme-secoue3 dub-secoue4 enfer-secoue4 prisme-secoue3-confort dub-secoue4-confort enfer-secoue4-confort)
mkdir -p "$R/moments" "$F"; export APP=$FILM R F S O T; rm -f "$F"/*.compte
# Un film qui ne montre pas ce que son nom annonce ne prouve rien : un tiers des images dans le lieu, un sixième avec le
# gardien, la salle ou la scène. Le jeu écrit ce qu'il a montré à la fin du journal (« vu : dub2 3100, gardien1 1200, »).
montre() {
  local n=$1 tout=$(ls "$F/$1" | wc -l) g=prisme l="" q="" b=""
  case $n in enfer*|*-enfer*) g=enfer;; dub*|*-dub*) g=dub;; esac
  case $n in *-l[0-9]*) l=${n##*-l}; l=$g${l%%-*};; esac
  case $n in gardien*|salle*) q=${n%%-*};; ouverture*-c[0-9]*) q=scene$(expr "$n" : '.*-c\([0-9]\)');; matin*-c[0-9]*) q=matin$(expr "$n" : '.*-c\([0-9]\)');; esac
  case $n in *-b[0-9]*) b=butin$(expr "$n" : '.*-b\([0-9]*\)');; esac
  sed -n 's/^vu ://p' "$F/$n.journal" | tr ',' '\n' | awk -v l="$l" -v q="$q" -v b="$b" -v t="$tout" '
    $1 == l { x = $2 } $1 == q { y = $2 } $1 == b { z = $2 } END { exit !((l == "" || x >= t / 3) && (q == "" || y >= t / 6) && (b == "" || z >= t / 3)) }'
}
un() { # un film : le tourner, le mesurer, l'effacer. 140 temps par minute ; le Dub bat à demi-temps.
  local n=$1; MAISON=$T/domicile/eclairs-$n bash "$S/outils/filmer.sh" "$F" "$n"
  [ -f "$F/$n.fait" ] || { echo "film manqué : $n" > "$F/$n.compte"; return; }
  montre "$n" || { echo "film manqué : $n ne montre pas ce que dit son nom ($(grep '^vu :' "$F/$n.journal"))" > "$F/$n.compte"; cat "$F/$n.compte"; [ -n "${GARDER:-}" ] || rm -rf "${F:?}/${n:?}" "$F/$n.fait"; return; }
  "$O/mesurer" --eclairs "$F/$n" --nom "$n" --images "$R/moments/$n" --battement 2.3333 --battement 1.1667 > "$F/$n.compte"
  grep "VERDICT" "$F/$n.compte"
  [ -n "${GARDER:-}" ] || rm -rf "${F:?}/${n:?}" "$F/$n.fait"
}
export -f un montre
printf '%s\n' "${noms[@]}" | xargs -P "${ENSEMBLE:-4}" -I{} bash -c 'un {}'
{ echo "Contrôle des éclairs (WCAG 2.3.1), $(date '+%d/%m/%Y %H:%M'). Règle et simplifications : outils/eclairs.hpp, ECLAIRS.md."; echo
  for n in "${noms[@]}"; do grep -h "VERDICT\|manqué" "$F/$n.compte"; done; echo
  for n in "${noms[@]}"; do cat "$F/$n.compte"; echo; done; } > "$R/eclairs.txt"
! grep -q "manqué" "$F"/*.compte || exit 1
! grep -q "NON CONFORME" "$F"/*.compte || exit 3
