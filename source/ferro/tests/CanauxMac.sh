#!/bin/bash
# Contrôle négatif sur métadonnées temporaires, sans trousseau ni accès réseau.
set -euo pipefail
f="$(cd "$(dirname "$0")/.." && pwd)"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
app="$d/Ricochey Voyage C1.app"
mkdir -p "$app/Contents"
for id in fr.estrasse.ricochey.voyage.c1 fr.estrasse.ricochey.voyage.local fr.estrasse.ricochey.virages.local;do
    printf '{"CFBundleIdentifier":"%s","CFBundleShortVersionString":"0.1.9"}\n' "$id" > "$app/Contents/Info.plist"
    for script in verifier-distribution-mac.sh verifier-preflight-store.sh; do
        rc=0
        /bin/bash "$f/$script" "$app" >"$d/sortie" 2>&1 || rc=$?
        test "$rc" = 2 && grep -q '^Identifiant de distribution incorrect' "$d/sortie" || {
            cat "$d/sortie" >&2
            exit 1
        }
        echo "OK $script refuse $id avant la vérification de signature"
    done
done
