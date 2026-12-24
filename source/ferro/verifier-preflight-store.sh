#!/usr/bin/env bash
# Contrôle de séparation des profils. Ne valide pas l'admission au Store.
set -euo pipefail
app="$1"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
# Bash 3.2 ne quitte pas forcément sur un test [[ … ]] isolé sous set -e.
[[ $(/usr/bin/plutil -extract CFBundleIdentifier raw "$app/Contents/Info.plist") == fr.estrasse.ricochey.ferro ]] || {
    echo "Identifiant de distribution incorrect. Le profil de test doit rester isolé." >&2
    exit 2
}
/usr/bin/codesign --verify --deep --strict "$app"
# Les codesign récents écrivent par défaut une vue lisible « [Dict] »
# qui n'est pas un plist. Exiger explicitement la représentation XML.
/usr/bin/codesign -d --entitlements :- --xml "$app" >"$d/droits.plist" 2>/dev/null
python3 - "$d/droits.plist" <<'PYDROITS'
import plistlib
import sys
try:
    with open(sys.argv[1], "rb") as f:
        droits = plistlib.load(f)
except (OSError, ValueError, plistlib.InvalidFileException):
    sys.exit("Profil Store : droits XML absents ou invalides.")
if not isinstance(droits, dict) or droits.get("com.apple.security.app-sandbox") is not True:
    sys.exit("Profil Store : App Sandbox doit être activée.")
for droit in ("network.client", "network.server"):
    if droits.get(f"com.apple.security.{droit}", False) is not False:
        sys.exit(f"Profil Store : droit réseau inattendu ({droit}).")
PYDROITS
/usr/bin/strings "$app/Contents/MacOS/Ricochey" > "$d/chaines"
/usr/bin/nm "$app/Contents/MacOS/Ricochey" > "$d/symboles"
if grep -Eq 'CHECK FOR UPDATES|browser_download_url|api.github.com/repos' "$d/chaines" ||
   grep -Eq 'miseajour.*ouvrir' "$d/symboles"; then
    echo "Mise à jour hors boutique détectée dans le profil Store." >&2;exit 6
fi
printf 'Profil Store de précontrôle : sandbox active, client GitHub et mises à jour internes absents.\n'
