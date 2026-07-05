#!/bin/zsh
# Rapatrie les niveaux RICOCHEY d'un appareil vers ce Mac (horodaté dans levels/).
#   ./fetch-levels.sh ipad|iphone|mac      (défaut : ipad)
set -e
DIR="$(cd "$(dirname "$0")" && pwd)/levels"
mkdir -p "$DIR"
TS=$(date +%Y%m%d_%H%M)
SRC="${1:-ipad}"
case "$SRC" in
  ipad)   DEV=8CEA0F29-8530-548F-A84A-0160FCC4A755 ;;
  iphone) DEV=FC7BB81E-CEE5-533E-8946-F16C4C1A8E08 ;;
  mac)
    cp "$HOME/Library/Application Support/Godot/app_userdata/Ricochey/ricochey_levels.json" "$DIR/ricochey_levels_mac_$TS.json"
    echo "OK -> $DIR/ricochey_levels_mac_$TS.json"; exit 0 ;;
  *) echo "usage: $0 ipad|iphone|mac"; exit 1 ;;
esac
xcrun devicectl device copy from --device $DEV \
  --domain-type appDataContainer --domain-identifier com.m4d135.ricochey \
  --source Documents/ricochey_levels.json \
  --destination "$DIR/ricochey_levels_${SRC}_$TS.json"
echo "OK -> $DIR/ricochey_levels_${SRC}_$TS.json"
