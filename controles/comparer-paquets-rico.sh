#!/bin/bash
: "${REF_FERRO:?charger env.sh}"
# Preuve de bascule C1 en Rust : les deux applications d'origine, construites
# depuis des copies des témoins, contre les deux applications Rust construites
# par controles/construire-rico.sh. Puis les images Mac, l'emballage et les
# fautes volontaires. S'exécute seul après env.sh ; rien d'affiché, rien de sonné.
set -euo pipefail
ici="$(cd "$(dirname "$0")" && pwd)"
# Sous SORTIES, pas sous TMPDIR : un paquet lancé depuis un chemin à double
# barre oblique fait écrire une ligne sandbox dans la sortie de l'application.
dest="$(mktemp -d "${SORTIES:?}/comparer-paquets-rico.XXXXXX")"
trap 'if [ "$?" -eq 0 ]; then rm -rf -- "$dest"; else echo "Dossier de preuve conservé : $dest" >&2; fi' EXIT
cible="${CARGO_TARGET_DIR:?}"
outils="${LLVM_MINGW:?}/bin"
mac_temoin="${C1_MAC_TEMOIN:?}/source/ferro"
win_temoin="${C1_WIN_TEMOIN:?}/source/ferro"
echo "Dossier de preuve : $dest"

# 1. Ressources Rust (utilisées aussi pour le paquet Windows d'origine).
(cd "$ici/.." && lourd cargo build --release --locked -q -p ricochey --bin ressources)

# 2. Original Mac, depuis une copie du témoin.
cp -cR "${C1_MAC_TEMOIN:?}" "$dest/mac-src.partiel"
mv "$dest/mac-src.partiel" "$dest/mac-src"
RICOCHEY_CANDIDAT_VOYAGE=1 lourd bash "$dest/mac-src/source/ferro/construire.sh" "$dest/orig-mac" >"$dest/orig-mac.log" 2>&1

# 3. Original Windows, comme controles/essai-hote-win.sh.
f="$win_temoin"
(cd "$f/windows" && "$outils/x86_64-w64-mingw32-windres" -DRICOCHEY_CANDIDAT_VOYAGE=1 -I . -i Ricochey.rc -o "$dest/icone.o" -O coff)
python3 "$f/niveaux.py" "$dest/gen" >/dev/null
mkdir -p "$dest/orig-win"
"${CXX_WINDOWS:?}" -std=c++20 -O2 -ffp-contract=off -static -municode -mwindows -pthread -w \
    -DRICOCHEY_DEMO_REALISATION_WIN=1 -DRICOCHEY_VIRAGES_LOCAL=1 -DRICOCHEY_VOYAGE_VIRAGE=1 -DRICOCHEY_CANDIDAT_VOYAGE=1 \
    -I"$f" -I"$dest/gen" -I"$f/tests" -I"$f/heritage/moteur/Public" \
    "$f/windows/"{Fenetre,Sortie}.cpp "$f/"{Simulation,Niveaux,Partie,Portes,Son}.cpp \
    "$f/heritage/moteur/Private/"{RicocheyAutoPilotBrain,RicocheyGamepadControls}.cpp "$dest/icone.o" \
    -ld3d11 -ld3dcompiler -ldxgi -lwinmm -lshell32 -lole32 -lwindowscodecs -luuid -lgdi32 -lgdiplus -lversion -ladvapi32 -lpsapi \
    -o "$dest/orig-win/Ricochey.exe"
"$cible/release/ressources" windows "$f" "$dest/orig-win/Ressources" "$dest/recu-orig.log" >"$dest/orig-win.log"
cp "$f/windows/Jeu.hlsl" "$dest/orig-win/Ressources/"

# 4. Applications Rust, par construire-rico.sh.
bash "$ici/construire-rico.sh" mac "$mac_temoin" "$dest/rust-mac"
bash "$ici/construire-rico.sh" windows "$win_temoin" "$dest/rust-win"

liste() { (cd "$1" && find . -type f | sed 's|^\./||' | sort); }

# 5. Paquet Mac : même liste et mêmes octets, sauf exécutable, signature, .metal.
comparer_mac() {
    local orig="$1" rust="$2" n=0
    diff <(liste "$orig" | grep -vE '^Ricochey\.app/Contents/(MacOS/Ricochey|_CodeSignature/.*|\S+\.metal)$') \
         <(liste "$rust" | grep -vE '^Ricochey\.app/Contents/(MacOS/Ricochey|_CodeSignature/.*|\S+\.metal)$') || return 1
    local fichier
    while IFS= read -r fichier; do
        case "$fichier" in
            *MacOS/Ricochey|*_CodeSignature/*|*.metal) continue ;;
        esac
        cmp "$orig/$fichier" "$rust/$fichier" || return 1
        n=$((n + 1))
    done < <(liste "$orig")
    cmp "$orig/Ricochey.app/Contents/Info.plist" "$rust/Ricochey.app/Contents/Info.plist" || return 1
    [ "$(xcrun vtool -show-build "$orig/Ricochey.app/Contents/MacOS/Ricochey" | awk '$1=="minos"||$1=="sdk"{printf "%s %s ",$1,$2}')" = \
      "$(xcrun vtool -show-build "$rust/Ricochey.app/Contents/MacOS/Ricochey" | awk '$1=="minos"||$1=="sdk"{printf "%s %s ",$1,$2}')" ] || return 1
    lipo "$orig/Ricochey.app/Contents/MacOS/Ricochey" -verify_arch arm64 || return 1
    lipo "$rust/Ricochey.app/Contents/MacOS/Ricochey" -verify_arch arm64 || return 1
    codesign --verify --strict --deep "$orig/Ricochey.app" || return 1
    codesign --verify --strict --deep "$rust/Ricochey.app" || return 1
    [ -z "$(find "$rust" -name '*.metal' -print -quit)" ] || return 1
    echo "Mac : $n fichiers identiques octet pour octet, Info.plist égal, minos et SDK égaux, arm64, signatures locales"
}
comparer_mac "$dest/orig-mac" "$dest/rust-mac"

# 6. Paquet Windows : même liste et mêmes octets, sauf exécutable et Jeu.hlsl ;
#    les surfaces PNG sont comparées par pixels.
lourd xcrun clang++ -std=c++20 -O2 "$mac_temoin/moteur/Masques.cpp" -lz -o "$dest/masques"
pixels() {
    local d; d="$(mktemp -d "$dest/pixels.XXXXXX")"
    for image in "$1"/*.png; do "$dest/masques" "$image" "$d/$(basename "$image" .png)"; done
    (cd "$d" && shasum -a 256 T_*)
}
comparer_win() {
    local orig="$1" rust="$2" n=0
    diff <(liste "$orig" | grep -vE '^Ricochey\.exe$|Jeu\.hlsl$') \
         <(liste "$rust" | grep -vE '^Ricochey\.exe$|Jeu\.hlsl$') || return 1
    local fichier
    while IFS= read -r fichier; do
        case "$fichier" in
            Ricochey.exe|*Jeu.hlsl|*/Surfaces/*.png) continue ;;
        esac
        cmp "$orig/$fichier" "$rust/$fichier" || return 1
        n=$((n + 1))
    done < <(liste "$orig")
    diff <(pixels "$orig/Ressources/Surfaces") <(pixels "$rust/Ressources/Surfaces") || return 1
    [ "$(find "$rust/Ressources/Surfaces" -name '*.png' | wc -l | tr -d ' ')" = "40" ] || return 1
    local r1 r2
    r1="$("$outils/llvm-readobj" --coff-resources "$orig/Ricochey.exe")"
    r2="$("$outils/llvm-readobj" --coff-resources "$rust/Ricochey.exe")"
    for type in "Type: ICON" "Type: GROUP_ICON" "Type: VERSIONINFO"; do
        grep -q "$type" <<<"$r1" || return 1; grep -q "$type" <<<"$r2" || return 1
    done
    diff <(grep -E 'Type: (ICON|GROUP_ICON|VERSIONINFO)|Name: \(ID|Language: \(ID|DataSize:' <<<"$r1") \
         <(grep -E 'Type: (ICON|GROUP_ICON|VERSIONINFO)|Name: \(ID|Language: \(ID|DataSize:' <<<"$r2") || return 1
    for exe in "$orig/Ricochey.exe" "$rust/Ricochey.exe"; do
        python3 - "$exe" <<'PY' || { echo "Version ou description absente : $exe" >&2; exit 1; }
import sys
data = open(sys.argv[1], 'rb').read()
sys.exit(0 if '0.1.9.54'.encode('utf-16le') in data and 'Ricochey Voyage C1'.encode('utf-16le') in data else 1)
PY
        python3 - "$outils/llvm-readobj" "$exe" <<'PY' || { echo "Version numérique 0.1.9.54 absente : $exe" >&2; exit 1; }
import struct, subprocess, sys
sortie = subprocess.run([sys.argv[1], '--coff-resources', sys.argv[2]], check=True, capture_output=True, text=True).stdout
lignes = sortie.splitlines()
for i, ligne in enumerate(lignes):
    if 'Type: VERSIONINFO' not in ligne:
        continue
    octets = bytearray()
    for suivante in lignes[i:]:
        if 'Data (' in suivante:
            continue
        if suivante.strip() == ')':
            break
        for groupe in suivante.split(':', 1)[-1].split('|')[0].split():
            if len(groupe) == 8 and all(c in '0123456789ABCDEF' for c in groupe):
                octets.extend(bytes.fromhex(groupe))
    idx = octets.find(b'\xbd\x04\xef\xfe')
    if idx < 0 or len(octets) < idx + 24:
        sys.exit(1)
    ms, ls, pms, pls = struct.unpack_from('<IIII', octets, idx + 8)
    sys.exit(0 if (ms >> 16, ms & 0xFFFF, ls >> 16, ls & 0xFFFF) == (0, 1, 9, 54)
             and (pms >> 16, pms & 0xFFFF, pls >> 16, pls & 0xFFFF) == (0, 1, 9, 54) else 1)
sys.exit(1)
PY
        "$outils/llvm-readobj" --file-headers "$exe" | grep -q "Machine: IMAGE_FILE_MACHINE_AMD64" || return 1
        "$outils/llvm-readobj" --file-headers "$exe" | grep -q "Subsystem: IMAGE_SUBSYSTEM_WINDOWS_GUI" || return 1
    done
    "$outils/llvm-readobj" --coff-imports "$rust/Ricochey.exe" | awk '/^ *Name: /{print tolower($2)}' | sort -u >"$dest/dll-rust"
    ! grep -E 'libunwind|libc\+\+|libgcc|winpthread' "$dest/dll-rust" || return 1
    echo "Windows : $n fichiers identiques octet pour octet, 40 surfaces aux mêmes pixels, même icône et même version, même sous-système graphique"
}
comparer_win "$dest/orig-win" "$dest/rust-win"

# 7. Images Mac du paquet Rust construit de zéro.
ESSAIS="campagne clavier voyage" SCENARIOS="menus muet" PAQUET_RUST_PRETE="$dest/rust-mac/Ricochey.app" \
    lourd bash "$ici/comparer-hote-mac.sh"

# 8. Emballage des deux dossiers, puis refus d'écraser.
python3 -B "$ici/emballer-c1.py" "$dest/rust-mac" "$dest/rust-win" "$dest/paquets"
if python3 -B "$ici/emballer-c1.py" "$dest/rust-mac" "$dest/rust-win" "$dest/paquets" >"$dest/emballer-2.log" 2>&1; then
    echo "Emballage : refus d'écraser non vu" >&2; exit 1
fi
echo "Emballage : seconde passe refusée"

# 9. Fautes volontaires : chacune doit être vue.
attendre_echec() { echo "Faute attendue : $1"; shift; if "$@" >"$dest/faute.log" 2>&1; then echo "Faute non vue : $1" >&2; exit 1; fi; echo "  vue"; }
cp -cR "$dest/rust-mac" "$dest/faute-mac"
rm "$dest/faute-mac/Ricochey.app/Contents/Resources/Pont-R01.jpg"
attendre_echec "Mac, ressource absente" python3 -B "$ici/emballer-c1.py" "$dest/faute-mac" "$dest/rust-win" "$dest/faute-1"
cp -cR "$dest/rust-mac" "$dest/faute-mac2"
plutil -replace CFBundleVersion -string 55 "$dest/faute-mac2/Ricochey.app/Contents/Info.plist"
attendre_echec "Mac, version changée" python3 -B "$ici/emballer-c1.py" "$dest/faute-mac2" "$dest/rust-win" "$dest/faute-2"
cp -cR "$dest/rust-win" "$dest/faute-win"
"$outils/llvm-objcopy" --remove-section .rsrc "$dest/faute-win/Ricochey.exe"
attendre_echec "Windows, icône oubliée" python3 -B "$ici/emballer-c1.py" "$dest/rust-mac" "$dest/faute-win" "$dest/faute-3"
printf 'int main(void){return 0;}' >"$dest/dummy.c"
lourd xcrun clang -arch arm64 -mmacosx-version-min=12.0 "$dest/dummy.c" -o "$dest/dummy"
cp -cR "$dest/rust-mac" "$dest/faute-mac3"
cp "$dest/dummy" "$dest/faute-mac3/Ricochey.app/Contents/MacOS/Ricochey"
codesign --force --sign - "$dest/faute-mac3/Ricochey.app" 2>/dev/null
attendre_echec "Mac, mauvaise version de macOS" python3 -B "$ici/emballer-c1.py" "$dest/faute-mac3" "$dest/rust-win" "$dest/faute-4"
cp -cR "$dest/rust-win" "$dest/faute-win2"
cp "$win_temoin/windows/Jeu.hlsl" "$dest/faute-win2/Ressources/Jeu.hlsl"
attendre_echec "Windows, Jeu.hlsl en trop" python3 -B "$ici/emballer-c1.py" "$dest/rust-mac" "$dest/faute-win2" "$dest/faute-5"
cp -cR "$dest/rust-win" "$dest/faute-win3"
: >"$dest/faute-win3/faux.dll"
attendre_echec "Windows, DLL à livrer" python3 -B "$ici/emballer-c1.py" "$dest/rust-mac" "$dest/faute-win3" "$dest/faute-6"
cp -cR "$dest/rust-mac" "$dest/faute-mac4"
cp "$mac_temoin/moteur/Jeu.metal" "$dest/faute-mac4/Ricochey.app/Contents/Resources/Jeu.metal"
attendre_echec "Mac, .metal en trop" python3 -B "$ici/emballer-c1.py" "$dest/faute-mac4" "$dest/rust-win" "$dest/faute-7"
cp -cR "$dest/rust-win" "$dest/faute-win4"
rm "$dest/faute-win4/Ressources/Surfaces/T_bamboo_slats_BC.png"
attendre_echec "Windows, surface absente" python3 -B "$ici/emballer-c1.py" "$dest/rust-mac" "$dest/faute-win4" "$dest/faute-8"
cp "$dest/rust-win/Ricochey.exe" "$dest/faute-win5.exe"
python3 - "$dest/faute-win5.exe" <<'PY'
import sys
chemin = sys.argv[1]
data = open(chemin, 'rb').read().replace('0.1.9.54'.encode('utf-16le'), '0.1.9.55'.encode('utf-16le'))
open(chemin, 'wb').write(data)
PY
mkdir -p "$dest/faute-win5"; cp "$dest/faute-win5.exe" "$dest/faute-win5/Ricochey.exe"; cp -cR "$dest/rust-win/Ressources" "$dest/faute-win5/Ressources"
attendre_echec "Windows, version changée" python3 -B "$ici/emballer-c1.py" "$dest/rust-mac" "$dest/faute-win5" "$dest/faute-9"
# Comptes exacts, après re-signature : un fichier de moins ne doit pas
# passer pour une surface ou un maillage « présent » mais incomplet.
cp -cR "$dest/rust-mac" "$dest/faute-mac6"
rm "$dest/faute-mac6/Ricochey.app/Contents/Resources/Surfaces/T_bamboo_slats_BC.png"
codesign --force --sign - "$dest/faute-mac6/Ricochey.app" 2>/dev/null
attendre_echec "Mac, surface PNG absente, re-signé" python3 -B "$ici/emballer-c1.py" "$dest/faute-mac6" "$dest/rust-win" "$dest/faute-10"
cp -cR "$dest/rust-mac" "$dest/faute-mac7"
rm "$dest/faute-mac7/Ricochey.app/Contents/Resources/Maillages/Ball.sommets"
codesign --force --sign - "$dest/faute-mac7/Ricochey.app" 2>/dev/null
attendre_echec "Mac, maillage absent, re-signé" python3 -B "$ici/emballer-c1.py" "$dest/faute-mac7" "$dest/rust-win" "$dest/faute-11"
cp -cR "$dest/rust-win" "$dest/faute-win6"
rm "$dest/faute-win6/Ressources/Maillages/Ball.sommets"
attendre_echec "Windows, maillage absent" python3 -B "$ici/emballer-c1.py" "$dest/rust-mac" "$dest/faute-win6" "$dest/faute-12"
# Noms exacts : un renommage conserve l'effectif, un fichier en trop le
# dépasse ; les deux doivent être refusés, re-signature comprise.
cp -cR "$dest/rust-mac" "$dest/faute-mac8"
mv "$dest/faute-mac8/Ricochey.app/Contents/Resources/Surfaces/T_bamboo_slats_BC.png" \
   "$dest/faute-mac8/Ricochey.app/Contents/Resources/Surfaces/ZZZ_BC.png"
codesign --force --sign - "$dest/faute-mac8/Ricochey.app" 2>/dev/null
attendre_echec "Mac, surface renommée, re-signé" python3 -B "$ici/emballer-c1.py" "$dest/faute-mac8" "$dest/rust-win" "$dest/faute-13"
cp -cR "$dest/rust-win" "$dest/faute-win7"
mv "$dest/faute-win7/Ressources/Maillages/Ball.sommets" "$dest/faute-win7/Ressources/Maillages/ZZZ.sommets"
attendre_echec "Windows, maillage renommé" python3 -B "$ici/emballer-c1.py" "$dest/rust-mac" "$dest/faute-win7" "$dest/faute-14"
cp -cR "$dest/rust-mac" "$dest/faute-mac9"
: >"$dest/faute-mac9/Ricochey.app/Contents/Resources/EXTRA.txt"
codesign --force --sign - "$dest/faute-mac9/Ricochey.app" 2>/dev/null
attendre_echec "Mac, fichier en trop, re-signé" python3 -B "$ici/emballer-c1.py" "$dest/faute-mac9" "$dest/rust-win" "$dest/faute-15"
# Source manquante : construire-rico.sh mac doit refuser avant de signer.
cp -cR "$mac_temoin" "$dest/ferro-fautif"
rm "$dest/ferro-fautif/heritage/ressources/Surfaces/bamboo_slats/T_bamboo_slats_BC.png"
if bash "$ici/construire-rico.sh" mac "$dest/ferro-fautif" "$dest/faute-mac10" >"$dest/faute.log" 2>&1; then echo "Faute non vue : Mac, source _BC.png absente acceptée" >&2; exit 1; fi
echo "Faute vue : Mac, source _BC.png absente"
cp -cR "$mac_temoin" "$dest/ferro-fautif2"
rm "$dest/ferro-fautif2/heritage/ressources/Surfaces/bamboo_slats/T_bamboo_slats_ORME.png"
if bash "$ici/construire-rico.sh" mac "$dest/ferro-fautif2" "$dest/faute-mac11" >"$dest/faute.log" 2>&1; then echo "Faute non vue : Mac, source _ORME.png absente acceptée" >&2; exit 1; fi
echo "Faute vue : Mac, source _ORME.png absente"
# Fichiers vides : les noms sont bons, la taille ne l'est pas.
cp -cR "$dest/rust-mac" "$dest/faute-mac12"
: >"$dest/faute-mac12/Ricochey.app/Contents/Resources/Surfaces/T_bamboo_slats_BC.png"
codesign --force --sign - "$dest/faute-mac12/Ricochey.app" 2>/dev/null
attendre_echec "Mac, surface vide, re-signé" python3 -B "$ici/emballer-c1.py" "$dest/faute-mac12" "$dest/rust-win" "$dest/faute-16"
cp -cR "$dest/rust-win" "$dest/faute-win8"
: >"$dest/faute-win8/Ressources/Surfaces/T_bamboo_slats_BC.png"
attendre_echec "Windows, surface vide" python3 -B "$ici/emballer-c1.py" "$dest/rust-mac" "$dest/faute-win8" "$dest/faute-17"
cp -cR "$dest/rust-win" "$dest/faute-win9"
: >"$dest/faute-win9/Ressources/Maillages/Ball.sommets"
attendre_echec "Windows, maillage vide" python3 -B "$ici/emballer-c1.py" "$dest/rust-mac" "$dest/faute-win9" "$dest/faute-18"
# Source renommée : le nom attendu disparaît des deux côtés, avant signature.
cp -cR "$mac_temoin" "$dest/ferro-fautif3"
mv "$dest/ferro-fautif3/heritage/ressources/Surfaces/bamboo_slats/T_bamboo_slats_BC.png" \
   "$dest/ferro-fautif3/heritage/ressources/Surfaces/bamboo_slats/T_ZZZ_BC.png"
if bash "$ici/construire-rico.sh" mac "$dest/ferro-fautif3" "$dest/faute-mac13" >"$dest/faute.log" 2>&1; then echo "Faute non vue : Mac, source renommée acceptée" >&2; exit 1; fi
echo "Faute vue : Mac, source renommée"
cp -cR "$win_temoin" "$dest/ferro-fautif4"
mv "$dest/ferro-fautif4/heritage/ressources/Surfaces/bamboo_slats/T_bamboo_slats_BC.png" \
   "$dest/ferro-fautif4/heritage/ressources/Surfaces/bamboo_slats/T_ZZZ_BC.png"
if bash "$ici/construire-rico.sh" windows "$dest/ferro-fautif4" "$dest/faute-win10" >"$dest/faute.log" 2>&1; then echo "Faute non vue : Windows, source renommée acceptée" >&2; exit 1; fi
echo "Faute vue : Windows, source renommée"
cp -cR "$dest/rust-mac" "$dest/faute-mac5"
python3 - "$dest/faute-mac5/Ricochey.app/Contents/Resources/Pont-R01.jpg" <<'PY'
import sys
chemin = sys.argv[1]
data = bytearray(open(chemin, 'rb').read()); data[100] ^= 1
open(chemin, 'wb').write(data)
PY
if comparer_mac "$dest/orig-mac" "$dest/faute-mac5" >"$dest/faute.log" 2>&1; then echo "Faute non vue : Mac, octet de ressource changé" >&2; exit 1; fi
echo "Faute vue : Mac, octet de ressource changé"
if bash "$ici/construire-rico.sh" mac "$mac_temoin" "$dest/rust-mac" >"$dest/faute.log" 2>&1; then echo "Faute non vue : sortie existante acceptée" >&2; exit 1; fi
echo "Faute vue : sortie existante refusée"
echo "RICOCHEY C1, paquets Rust comparés aux originaux, emballés, fautes vues"
