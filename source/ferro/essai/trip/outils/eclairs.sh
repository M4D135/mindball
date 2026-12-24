#!/bin/bash
# eclairs.sh [dossier de sortie] [noms de films] : contrôle des éclairs (WCAG 2.3.1), hors écran, sans fenêtre ni haut-parleur.
#   Filme à 60 images par seconde, mesure (outils/eclairs.hpp dit la règle), écrit <sortie>/eclairs.txt et <sortie>/moments/*.png.
#   Sans noms : les six parties, avec la musique, puis les mêmes en Confort. Compter dix à vingt minutes, quatre films à la fois
#   (ENSEMBLE=n), et 20 Go de place, rendus à la fin.
#   GARDER=1 garde les films. F : dossier des films. FILM : application à filmer (celle de env.sh par défaut).
# Code 3 si un film dépasse trois éclairs par seconde.
set -u
ici=$(cd "$(dirname "$0")" && pwd); . "$ici/env.sh"; outils
R=${1:-$T/photos/revue-4/eclairs-apres}; shift 2>/dev/null
F=${F:-$T/tmp/eclairs/films}; FILM=${FILM:-$A}
noms=("$@"); [ ${#noms[@]} = 0 ] && noms=(prisme-musique dub-musique enfer-musique enfer-rates-musique rates-musique ouverture-penombre-fin-musique
  prisme-confort dub-confort enfer-confort enfer-rates-confort rates-confort ouverture-penombre-fin-confort)
mkdir -p "$R/moments" "$F"; export APP=$FILM R F S O T; rm -f "$F"/*.compte
un() { # un film : le tourner, le mesurer, l'effacer. 140 temps par minute ; le Dub bat à demi-temps.
  local n=$1; MAISON=$T/domicile/eclairs-$n bash "$S/outils/filmer.sh" "$F" "$n"
  [ -f "$F/$n.fait" ] || { echo "film manqué : $n" > "$F/$n.compte"; return; }
  "$O/mesurer" --eclairs "$F/$n" --nom "$n" --images "$R/moments/$n" --battement 2.3333 --battement 1.1667 > "$F/$n.compte"
  grep "VERDICT" "$F/$n.compte"
  [ -n "${GARDER:-}" ] || rm -rf "${F:?}/${n:?}" "$F/$n.fait"
}
export -f un
printf '%s\n' "${noms[@]}" | xargs -P "${ENSEMBLE:-4}" -I{} bash -c 'un {}'
{ echo "Contrôle des éclairs (WCAG 2.3.1), $(date '+%d/%m/%Y %H:%M'). Règle et simplifications : outils/eclairs.hpp, ECLAIRS.md."; echo
  for n in "${noms[@]}"; do grep -h "VERDICT\|manqué" "$F/$n.compte"; done; echo
  for n in "${noms[@]}"; do cat "$F/$n.compte"; echo; done; } > "$R/eclairs.txt"
! grep -q "manqué" "$F"/*.compte || exit 1
! grep -q "NON CONFORME" "$F"/*.compte || exit 3
