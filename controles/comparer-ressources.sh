#!/bin/bash
# Paramètres facultatifs : source/ferro du témoin Mac, source/ferro du témoin Windows, dossier temporaire.
# WIC_C1 désigne les 40 PNG préparés sous Windows ; sans lui, leurs empreintes suffisent.
# CARGO=non réutilise les programmes Rust déjà construits, RAPIDE=oui s'arrête après les cas fabriqués.
set -euo pipefail
mac=${1:-${C1_MAC_TEMOIN:?}/source/ferro}
win=${2:-${C1_WIN_TEMOIN:?}/source/ferro}
dest=${3:-${SORTIES:?}/ressources}
ici="$(cd "$(dirname "$0")" && pwd)"
wic=${WIC_C1-$HOME/Projects/ricochey-preuves-conservees/Preproduction.EtAvIm/travail-win/direct/Ressources/Surfaces}
[ ! -e "$dest" ] || { echo "Exiger un dossier neuf : $dest" >&2; exit 2; }
mkdir -p "$dest"; dest="$(cd "$dest" && pwd)"
export PYTHONDONTWRITEBYTECODE=1
bin="${CARGO_TARGET_DIR:?}/release"
if [ "${CARGO:-oui}" = oui ]; then
    (cd "$ici/.." && cargo build --release -q -p ricochey --bin ressources --example ressources_c1)
fi
outil="${RESSOURCES_RUST:-$bin/ressources}"
lecteur="${LECTEUR_RUST:-$bin/examples/ressources_c1}"
total=0
egal(){ cmp "$1" "$2"; total=$((total+$(stat -f %z "$1"))); }

# 1. Cas fabriqués, passés au code d'origine et au code Rust.
python3 "$ici/ressources-c1.py" cas "$mac" "$dest"
xcrun clang++ -std=c++20 -O2 -w -I"$mac" "$ici/ressources-c1.cpp" -lz -o "$dest/masques-original"
"$dest/masques-original" "$dest/masques.cas" >"$dest/masques.original"
python3 "$ici/ressources-c1.py" maillages "$mac" "$dest/maillages.cas" >"$dest/maillages.original"
python3 "$ici/ressources-c1.py" demis "$dest/demis.cas" >"$dest/demis.original"
python3 "$ici/ressources-c1.py" radiances "$mac" "$dest/radiances.cas" >"$dest/radiances.original"
for genre in masques maillages demis radiances; do
    "$lecteur" "$genre" "$dest/$genre.cas" >"$dest/$genre.rust"
    egal "$dest/$genre.original" "$dest/$genre.rust"
done
echo "Cas fabriqués : $total octets identiques"
[ "${RAPIDE:-non}" != oui ] || exit 0

# 2. Paquet Mac : les lignes de construire.sh sont exécutées telles quelles.
{
    echo 'set -euo pipefail; f=$1; app=$2; obj=$3; heritage="$f/heritage"; mkdir -p "$app/Resources"'
    sed -n '/^cp "$f\/ressources\/"/,/environnement\.py/p' "$mac/construire.sh"
} >"$dest/ressources-mac.sh"
grep -q sips "$dest/ressources-mac.sh"; grep -q 'environnement.py' "$dest/ressources-mac.sh"
mkdir "$dest/obj"
o="$dest/mac-original/Resources"; r="$dest/mac-rust"
comparer_mac(){
    bash "$dest/ressources-mac.sh" "$mac" "$dest/mac-original" "$dest/obj" >"$dest/mac.original"
    "$outil" mac "$mac" "$r" >"$dest/mac.rust"
    egal "$dest/mac.original" "$dest/mac.rust"
    # Les nuanceurs Metal viennent de ferro-nuanceurs, pas de cet outil.
    diff -r -x '*.metal' "$o" "$r"
}
comparer_mac
[ "$(find "$r" -type f | wc -l)" -eq 75 ]
total=$((total+$(find "$r" -type f -exec stat -f %z {} + | awk '{n+=$1} END {print n}')))
# Second passage : vides, anciens et titres périmés refaits, le reste conservé.
for d in "$o" "$r"; do
    : >"$d/Surfaces/T_oak_planks_BC.png"
    : >"$d/Surfaces/T_oak_planks_ORME.rgba"
    echo faux >"$d/Surfaces/T_gold_foil_N.png"; touch -t 200001010000 "$d/Surfaces/T_gold_foil_N.png"
    echo faux >"$d/Surfaces/T_gold_foil_ORME.rgba"; touch -t 200001010000 "$d/Surfaces/T_gold_foil_ORME.rgba"
    echo garde >"$d/Surfaces/T_led_tiles_BC.png"
    echo garde >"$d/Surfaces/T_led_tiles_ORME.rgba"
    echo titre >"$d/ricochey_title_wide.png"; echo titre >"$d/ricochey_title_portrait.png"
done
comparer_mac
grep -q garde "$r/Surfaces/T_led_tiles_BC.png"
[ "$(stat -f %z "$r/Surfaces/T_gold_foil_ORME.rgba")" -eq 1048576 ]
[ ! -e "$r/ricochey_title_wide.png" ]
echo "Paquet Mac : 75 fichiers identiques, second passage compris"
# Dates : un masque plus récent que son image mais plus vieux que le décodeur est refait.
p="$dest/petit"; mkdir -p "$p/heritage/ressources/Surfaces"
cp -cR "$mac/ressources" "$mac/moteur" "$p/"; cp -cR "$mac/heritage/ressources/Maillages" "$p/heritage/ressources/"
for s in oak_planks gold_foil led_tiles; do cp -cR "$mac/heritage/ressources/Surfaces/$s" "$p/heritage/ressources/Surfaces/"; done
find "$p/heritage" -name '*.png' -exec touch -t 200101010000 {} +
touch -t 201001010000 "$p/moteur/Masques.cpp"
for d in "$dest/petit-original/Resources" "$dest/petit-rust"; do
    mkdir -p "$d/Surfaces"
    for s in oak_planks gold_foil led_tiles; do for k in _BC.png _N.png _ORME.rgba; do echo garde >"$d/Surfaces/T_$s$k"; done; done
    touch -t 200501010000 "$d/Surfaces/T_oak_planks"_*      # après l'image, avant le décodeur
    touch -t 200101010000 "$d/Surfaces/T_gold_foil"_*       # même date que l'image
done
bash "$dest/ressources-mac.sh" "$p" "$dest/petit-original" "$dest/obj" >"$dest/petit.original"
"$outil" mac "$p" "$dest/petit-rust" >"$dest/petit.rust"
egal "$dest/petit.original" "$dest/petit.rust"
diff -r -x '*.metal' "$dest/petit-original/Resources" "$dest/petit-rust"
[ "$(cd "$dest/petit-rust/Surfaces" && grep -lx garde -- *)" = "$(printf 'T_led_tiles_BC.png\nT_led_tiles_N.png\nT_led_tiles_ORME.rgba\nT_oak_planks_BC.png\nT_oak_planks_N.png')" ]
echo "Dates des surfaces : mêmes fichiers refaits et conservés"

# 3. Paquet Windows construit par llvm-mingw : surfaces copiées sans réduction.
mkdir "$dest/win-original" "$dest/win-rust"
python3 "$win/windows/ressources.py" "$dest/win-original" >"$dest/win.original"
"$outil" windows "$win" "$dest/win-rust" >"$dest/win.rust"
egal "$dest/win.original" "$dest/win.rust"
diff -r "$dest/win-original" "$dest/win-rust"
[ "$(find "$dest/win-rust" -type f | wc -l)" -eq 54 ]
total=$((total+$(find "$dest/win-rust" -type f -exec stat -f %z {} + | awk '{n+=$1} END {print n}')))
rm -r "$dest/win-original" "$dest/win-rust"
echo "Paquet Windows sans réduction : 54 fichiers identiques"

# 4. Paquet Windows C1 : pixels comparés à ceux de WIC, décodés par Masques.cpp.
xcrun clang++ -std=c++20 -O2 "$mac/moteur/Masques.cpp" -lz -o "$dest/masques"
empreintes(){
    local d; d=$(mktemp -d "$dest/pixels.XXXXXX")
    for image in "$1"/*.png; do "$dest/masques" "$image" "$d/$(basename "$image" .png)"; done
    (cd "$d" && shasum -a 256 T_*); rm -r "$d"
}
mkdir "$dest/c1-rust"
"$outil" windows "$win" "$dest/c1-rust" "$dest/recu-rust.log" >"$dest/c1.rust"
empreintes "$dest/c1-rust/Surfaces" >"$dest/pixels.rust"
egal "$ici/surfaces-wic.sha256" "$dest/pixels.rust"
[ "$(grep -c ' 512 512 .* identique$' "$dest/recu-rust.log")" -eq 40 ]
[ "$(tail -1 "$dest/recu-rust.log")" = "OK 40 images RGBA identiques" ]
[ -z "$(find "$dest" -maxdepth 1 -name '.ressources-*')" ]
total=$((total+40*1048576))
if [ -d "$wic" ]; then
    empreintes "$wic" | cmp - "$ici/surfaces-wic.sha256"
    # ressources.py reçoit un outil qui rend les images de WIC conservées.
    cat >"$dest/outil-wic" <<O
#!/bin/bash
mkdir "\$2"; for i in "\$1"/*; do cp "$wic/\$(basename "\$i")" "\$2/"; done; echo OK
O
    chmod +x "$dest/outil-wic"; mkdir "$dest/c1-original"
    python3 "$win/windows/ressources.py" "$dest/c1-original" "$dest/outil-wic" "$dest/recu-original.log" >"$dest/c1.original"
    egal "$dest/c1.original" "$dest/c1.rust"
    diff -r -x Surfaces "$dest/c1-original" "$dest/c1-rust"
    diff <(ls "$dest/c1-original/Surfaces") <(ls "$dest/c1-rust/Surfaces")
    echo "Paquet Windows C1 : 40 surfaces aux pixels de WIC, autres fichiers identiques"
else
    echo "Paquet Windows C1 : 40 surfaces aux empreintes de WIC (images absentes, ressources.py non rejoué)"
fi

# 5. Refus : même code de sortie, même message pour les masques, mêmes fichiers laissés.
a="$dest/arbre"; mkdir -p "$a/heritage/ressources" "$a/windows" "$a/moteur"
cp -cR "$win/heritage/ressources/Maillages" "$win/heritage/ressources/Surfaces" "$a/heritage/ressources/"
cp -cR "$win/ressources" "$a/"; cp "$win/moteur/"{maillages,environnement}.py "$a/moteur/"; cp "$win/windows/ressources.py" "$a/windows/"
# Cet outil rend les images reçues, donc hors contrat dès la première lecture.
printf '#!/bin/bash\ncp -R "$1" "$2"\n' >"$dest/outil-copie"; chmod +x "$dest/outil-copie"
refuser(){
    local c1=0 c2=0; rm -rf "$dest/refus-original" "$dest/refus-rust"; mkdir "$dest/refus-original" "$dest/refus-rust"
    python3 "$a/windows/ressources.py" "$dest/refus-original" "$dest/outil-copie" "$dest/refus.log" >"$dest/refus.1" 2>/dev/null || c1=$?
    "$outil" windows "$a" "$dest/refus-rust" "$dest/refus.log" >"$dest/refus.2" 2>/dev/null || c2=$?
    [ $c1 = 1 ] && [ $c2 = 1 ] || { echo "Refus attendu : $1 ($c1, $c2)" >&2; exit 1; }
    diff -r "$dest/refus-original" "$dest/refus-rust"
}
s="$a/heritage/ressources/Surfaces"
mv "$s/oak_planks/T_oak_planks_N.png" "$dest/n.png"; refuser "39 surfaces"
cp "$s/oak_planks/T_oak_planks_BC.png" "$s/gold_foil/"; refuser "nom en double"
rm "$s/gold_foil/T_oak_planks_BC.png"; echo faux >"$s/oak_planks/T_oak_planks_N.png"; refuser "PNG illisible"
sips -Z 256 "$dest/n.png" --out "$s/oak_planks/T_oak_planks_N.png" >/dev/null; refuser "surface de 256 pixels"
mv "$dest/n.png" "$s/oak_planks/T_oak_planks_N.png"
echo faux >"$a/heritage/ressources/Maillages/SM_RicocheyBrick.glb"; refuser "GLB illisible"
echo faux >"$dest/faux.png"
masque(){
    local c1=0 c2=0
    "$dest/masques" "$@" 2>"$dest/masque.1" || c1=$?
    "$outil" masque "$@" 2>"$dest/masque.2" || c2=$?
    [ $c1 = "$c2" ] && [ $c1 != 0 ] || { echo "Codes différents : $c1, $c2" >&2; exit 1; }
}
image="$mac/heritage/ressources/Surfaces/oak_planks/T_oak_planks"
masque "$dest/faux.png" "$dest/x"; egal "$dest/masque.1" "$dest/masque.2"
masque "$dest/absent.png" "$dest/x"; egal "$dest/masque.1" "$dest/masque.2"
masque "${image}_BC.png" "$dest/x"; egal "$dest/masque.1" "$dest/masque.2"
masque "${image}_ORME.png" "$dest/absent/x"; egal "$dest/masque.1" "$dest/masque.2"
masque "$dest/faux.png"
[ ! -e "$dest/x" ]
echo "Refus : mêmes codes, messages et fichiers"

# 6. Essais d'origine, lancés sans modification sur l'outil Rust.
cat >"$dest/faux-cxx" <<F
#!/bin/bash
while [ "\$1" != -o ]; do shift; done
printf '#!/bin/bash\nexec "$outil" masque "\$1" "\$2"\n' >"\$2"; chmod +x "\$2"
F
sed -i '' 's/masque "$1" "$2"/masque "$@"/' "$dest/faux-cxx"
chmod +x "$dest/faux-cxx"
python3 "$mac/tests/Masques.py" "$dest/faux-cxx"
mkdir "$dest/essais" "$dest/essais/tests" "$dest/essais/moteur"
cp "$mac/tests/Environnement.py" "$dest/essais/tests/"
printf 'import os,sys\nos.execv("%s",["ressources","environnement",sys.argv[1]])\n' "$outil" >"$dest/essais/moteur/environnement.py"
python3 "$dest/essais/tests/Environnement.py"
rm -r "$dest"
echo "RICOCHEY C1, ressources : $total octets identiques"
