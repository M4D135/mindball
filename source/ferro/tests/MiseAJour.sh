#!/usr/bin/env bash
# Contrat sans Internet, ne touche jamais /Applications.
set -euo pipefail
export LC_ALL=C
ferro=$(cd "$(dirname "$0")/.." && pwd)
app="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
xcrun clang++ -std=c++20 -fobjc-arc -DRICOCHEY_TEST_MAJ=1 \
    "$ferro/MiseAJour.mm" -framework Cocoa -framework Security -o "$d/controle"
python3 - "$d/catalogue.json" "$d/hors.zip" <<'PY'
import json,sys,zipfile
def r(v, *, plateforme="Mac", draft=False):
    nom=f"Ricochey-{plateforme}-{v}.zip"
    tag=f"ferro-mac-v{v}"
    return {"draft":draft,"tag_name":tag,"assets":[{"name":nom,"state":"uploaded","size":1000,
        "digest":"sha256:"+"a"*64,"browser_download_url":f"https://github.com/M4D135/ricochey-pack/releases/download/{tag}/{nom}"}]}
r1,r2=r("0.1.10"),r("0.1.8")
tiers=r("2.0.0")
tiers["assets"][0]["browser_download_url"] = tiers["assets"][0]["browser_download_url"].replace("github.com", "exemple.invalid")
sans=r("3.0.0")
del sans["assets"][0]["digest"]
with open(sys.argv[1],"w") as f:
    json.dump([tiers,sans,r("9.0.0",draft=True),r("4.0.0",plateforme="Windows"),r("1.0.0-beta"),
               r("0.1.1"),r1,r2,r("0.1.2")],f)
with zipfile.ZipFile(sys.argv[2],"w") as f:
    f.writestr("../echappe","ne doit pas être extrait")
PY
"$d/controle" catalogue "$d/catalogue.json"
version=$(plutil -extract CFBundleShortVersionString raw "$app/Contents/Info.plist")
mkdir "$d/cible"
ditto "$app" "$d/cible/Ricochey.app"
plutil -replace CFBundleShortVersionString -string 0.0.1 "$d/cible/Ricochey.app/Contents/Info.plist"
codesign --force --sign - "$d/cible/Ricochey.app" > /dev/null 2>&1
ditto -c -k --sequesterRsrc --keepParent "$app" "$d/normal.zip"
taille=$(stat -f %z "$d/normal.zip")
sha=$(shasum -a 256 "$d/normal.zip" | cut -d' ' -f1)
"$d/controle" installer "$d/normal.zip" "$d/cible/Ricochey.app" "$version" "$sha" "$taille"
test "$(plutil -extract CFBundleShortVersionString raw "$d/cible/Ricochey.app/Contents/Info.plist")" = 0.0.1
refuse() {
    local rc=0
    "$d/controle" installer "$1" "$d/cible/Ricochey.app" "$2" "$3" "$4" || rc=$?
    test "$rc" = 3
    test "$(plutil -extract CFBundleShortVersionString raw "$d/cible/Ricochey.app/Contents/Info.plist")" = 0.0.1
}
refuse "$d/normal.zip" "$version" "$(printf '%064d' 0)" "$taille"
refuse "$d/normal.zip" "$version" "$sha" "$((taille-1))"
refuse "$d/normal.zip" 9.9.9 "$sha" "$taille"
refuse "$d/hors.zip" "$version" "$(shasum -a 256 "$d/hors.zip" | cut -d' ' -f1)" "$(stat -f %z "$d/hors.zip")"
test ! -e "$d/cible/echappe"
echo "Rejets : mauvais SHA, taille, version et chemin hors du ZIP. Version en place préservée."
