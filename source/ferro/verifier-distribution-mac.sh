#!/usr/bin/env bash
# Contrôle de livraison seulement : ne signe, ne publie et ne soumet rien.
set -euo pipefail
app="$1"
[[ -d "$app" ]] || { echo "Application introuvable." >&2; exit 2; }
plist="$app/Contents/Info.plist"
# Bash 3.2 ne quitte pas forcément sur un test [[ … ]] isolé sous set -e.
[[ $(/usr/bin/plutil -extract CFBundleIdentifier raw "$plist") == fr.estrasse.ricochey.ferro ]] || {
    echo "Identifiant de distribution incorrect. Le profil de test doit rester isolé." >&2
    exit 2
}
version=$(/usr/bin/plutil -extract CFBundleShortVersionString raw "$plist")
/usr/bin/codesign --verify --deep --strict "$app"
meta=$(/usr/bin/codesign -dvv "$app" 2>&1)
exiger(){ grep -Eq "$1" <<<"$meta" || { printf '%s\n' "$2" >&2; exit 3; }; }
exiger '^Authority=Developer ID Application:' "Signature Developer ID Application requise ; l'aperçu ad hoc n'est pas distribuable comme version commerciale."
exiger '^TeamIdentifier=[A-Z0-9]{10}$' "Équipe de signature manquante."
exiger '^CodeDirectory .*flags=.*\(.*runtime' "Hardened Runtime manquant."
exiger '^Timestamp=' "Horodatage de signature manquant."
/usr/sbin/spctl --assess --type execute "$app"
xcrun stapler validate "$app"
printf 'Ricochey %s : signature de distribution, Gatekeeper et ticket Apple vérifiés.\n' "$version"
