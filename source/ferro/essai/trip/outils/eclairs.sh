#!/bin/bash
# eclairs.sh [dossier de sortie] [noms de films] : contrôle des éclairs (WCAG 2.3.1), hors écran, sans fenêtre ni haut-parleur.
#   Filme à 60 images par seconde, mesure (ferro-rust/ressources/examples/mesurer/eclairs.rs dit la règle), écrit <sortie>/eclairs.txt et <sortie>/moments/*.png.
#   Sans noms : les six parties avec la musique, les mêmes en Confort, puis la main rapide et la souris secouée là où elles
#   dépassaient avant le garde-fou. Compter une demi-heure, quatre films à la fois
#   (ENSEMBLE=n), et 20 Go de place, rendus à la fin.
#   GARDER=1 garde les films. F : dossier des films. FILM : application à filmer (celle de env.sh par défaut).
#   CASES=1 : en 1024 × 662, écrire uniquement les moyennes linéaires des cases de 8, sans planches.
# Code 3 si un film dépasse trois éclairs par seconde.
set -u
ici=$(cd "$(dirname "$0")" && pwd); . "$ici/env.sh"; outils || exit 1
R=${1:-$T/photos/revue-4/eclairs-apres}; shift 2>/dev/null
F=${F:-$T/tmp/eclairs/films}; FILM=${FILM:-$A}
noms=("$@"); [ ${#noms[@]} = 0 ] && noms=(prisme-musique dub-musique enfer-musique enfer-rates-musique rates-musique ouverture-penombre-fin-musique
  prisme-confort dub-confort enfer-confort enfer-rates-confort rates-confort ouverture-penombre-fin-confort
  prisme-habitue prisme-habitue-s11 dub-habitue dub-habitue-s6 enfer-habitue-s6 enfer-habitue-s11
  ouverture-penombre-fin-secoue4 prisme-secoue3 dub-secoue4 enfer-secoue4 prisme-secoue3-confort dub-secoue4-confort enfer-secoue4-confort)
for n in "${noms[@]}"; do
  [[ $n =~ ^[a-z0-9]+(-[a-z0-9]+)*$ ]] || { echo "Nom de film invalide" >&2; exit 2; }
done
mkdir -p "$R/moments" "$F" || exit 1
export APP=$FILM R F S O T
for n in "${noms[@]}"; do rm -f "$F/$n.compte"; done
# Un film qui ne montre pas ce que son nom annonce ne prouve rien : un tiers des images dans le lieu, un sixième avec le
# gardien, la salle ou la scène. Le jeu écrit ce qu'il a montré à la fin du journal (« vu : dub2 3100, gardien1 1200, »).
montre() {
  local n=$1 tout=$(ls "$F/$1" | wc -l) g=prisme l="" q="" b=""
  local premier dernier suffixe=png
  [ "${CASES:-}" = 1 ] && suffixe=cases
  dernier=$(sed -n 's/^détail .* : \([0-9][0-9]*\) photos,.*/\1/p' "$F/$n.journal")
  # Le premier numéro peut être décalé par TRIP_PHOTO_DES ; la suite doit
  # rester continue jusqu’au dernier numéro annoncé, pause comprise.
  premier=$(sed -n "s/^séquence : \\([0-9]*\\) à $(( ${dernier:-0} - 1 )), 60 images\\/s, puis pause$/\\1/p" "$F/$n.journal")
  [[ $premier =~ ^[0-9]+$ && $dernier =~ ^[0-9]+$ ]] || return 1
  ls -1 "$F/$n" | awk -v p="$premier" -v d="$dernier" -v s="$suffixe" '
    !/^[0-9]+-/ || $0 !~ ("\\." s "$") || seen[$0+0]++ {bad=1}
    ($0+0==d) != ($0 ~ /-pause\./) {bad=1}
    NR==1 || $0+0<min {min=$0+0} $0+0>max {max=$0+0}
    END {exit (bad || NR<2 || max!=d || min!=p || min<1 || NR!=max-min+1)}' || return 1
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
  local code=0
  local images=(--images "$R/moments/$n")
  [ "${CASES:-}" = 1 ] && images=()
  "$O/mesurer" --eclairs "$F/$n" --nom "$n" "${images[@]}" --battement 2.3333 --battement 1.1667 > "$F/$n.compte" || code=$?
  if [[ $code != 0 && $code != 3 ]] || ! grep -q "^VERDICT $n : " "$F/$n.compte"; then
    echo "film manqué : $n, mesure incomplète (code $code)" >> "$F/$n.compte"
  fi
  grep "VERDICT" "$F/$n.compte"
  [ -n "${GARDER:-}" ] || rm -rf "${F:?}/${n:?}" "$F/$n.fait"
}
export -f un montre
printf '%s\n' "${noms[@]}" | xargs -P "${ENSEMBLE:-4}" -I{} bash -c 'un "$1"' _ {} || exit 1
{ echo "Contrôle des éclairs (WCAG 2.3.1), $(date '+%d/%m/%Y %H:%M'). Règle et simplifications : ferro-rust/ressources/examples/mesurer/eclairs.rs, ECLAIRS.md."; echo
  for n in "${noms[@]}"; do grep -h "VERDICT\|manqué" "$F/$n.compte"; done; echo
  for n in "${noms[@]}"; do cat "$F/$n.compte"; echo; done; } > "$R/eclairs.txt" || exit 1
for n in "${noms[@]}"; do
  grep -q "^VERDICT $n : " "$F/$n.compte" || exit 1
  ! grep -q "manqué" "$F/$n.compte" || exit 1
done
! grep -q "NON CONFORME" "$R/eclairs.txt" || exit 3
