#!/bin/zsh
# Pousse un pack de niveaux vers un appareil (ou l'app Mac) — avec BACKUP automatique de la cible.
#   ./push-levels.sh <fichier.json> ipad|iphone|mac
# ⚠️ ne pas ÉDITER sur l'appareil pendant un push (l'autosave écraserait) ; l'app est relancée après.
set -e
FILE="$1"; TGT="${2:-ipad}"
[ -f "$FILE" ] || { echo "fichier introuvable: $FILE"; exit 1; }
DIR="$(cd "$(dirname "$0")" && pwd)"
"$DIR/fetch-levels.sh" "$TGT" || echo "(backup de la cible impossible — je continue)"
case "$TGT" in
  ipad)   DEV=8CEA0F29-8530-548F-A84A-0160FCC4A755 ;;
  iphone) DEV=FC7BB81E-CEE5-533E-8946-F16C4C1A8E08 ;;
  mac)
    mkdir -p "$HOME/Library/Application Support/Godot/app_userdata/Ricochey"
    cp "$FILE" "$HOME/Library/Application Support/Godot/app_userdata/Ricochey/ricochey_levels.json"
    echo "OK -> app Mac (relance le jeu pour charger)"; exit 0 ;;
  *) echo "usage: $0 <fichier.json> ipad|iphone|mac"; exit 1 ;;
esac
xcrun devicectl device copy to --device $DEV \
  --source "$FILE" \
  --destination Documents/ricochey_levels.json \
  --domain-type appDataContainer --domain-identifier com.m4d135.ricochey
xcrun devicectl device process launch --terminate-existing --device $DEV com.m4d135.ricochey >/dev/null 2>&1 || true
echo "OK -> $TGT (app relancée, pack chargé)"
