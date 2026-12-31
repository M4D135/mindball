#!/bin/bash
# Préparer les contrôles x64 sans fenêtre, sans profil et sans GPU pour le PC.
set -eu
original=$1
candidat=$2
dest=$3
mkdir -p "$dest"
controle="$(cd "$(dirname "$0")" && pwd)"
export CXX_WINDOWS="${CXX_WINDOWS:-x86_64-w64-mingw32-clang++}"
flags=(-std=c++20 -ffp-contract=off -O2 -static -pthread -DWITH_DEV_AUTOMATION_TESTS=1 -DUE_BUILD_SHIPPING=0 -DRICOCHEY_QA=1)
libs=("${FERRO_RUST_WIN:?}/libricochey.a" -lpsapi -lkernel32 -lntdll -luserenv -lws2_32 -ldbghelp -loleaut32 -lpropsys -lruntimeobject -lole32 -lxinput1_4 -lhid -lcfgmgr32 -lsetupapi -ld3d11 -ld3dcompiler -ldxgi -lwinmm -lshell32 -lwindowscodecs -luuid -lgdi32 -lgdiplus -lversion -ladvapi32)
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
printf '#include "%s/VolumeBriqueMobile.hpp"\n#include "%s/VolumeBumper.hpp"\n' "$candidat" "$candidat" > "$tmp/Candidat.hpp"
printf '#include "Candidat.hpp"\n#include "%s/VolumeSphereMobile.hpp"\n' "$candidat" > "$tmp/Mobiles.hpp"
python3 "$original/niveaux.py" "$tmp/reference"
python3 "$candidat/niveaux.py" "$tmp/nouveau"
orig=(-I"$original" -I"$original/heritage/moteur/Public" -I"$tmp/reference" -I"$tmp")
nouveau=(-I"$candidat" -I"$candidat/heritage/moteur/Public" -I"$tmp/nouveau")
"$CXX_WINDOWS" "${flags[@]}" "${orig[@]}" "$controle/ricochey-volumes.cpp" "${libs[@]}" -o "$dest/Volumes.exe"
"$CXX_WINDOWS" "${flags[@]}" "${orig[@]}" "$controle/ricochey-mobiles.cpp" "$original/Niveaux.cpp" "${libs[@]}" -o "$dest/Mobiles.exe"
"$CXX_WINDOWS" "${flags[@]}" "${nouveau[@]}" "$candidat/tests/SphereMobile.cpp" "$candidat"/{Niveaux,Partie,Simulation}.cpp "$candidat/heritage/moteur/Private/RicocheyAutoPilotBrain.cpp" "${libs[@]}" -o "$dest/Partie.exe"
python3 - "$dest" <<'PY'
from pathlib import Path
import sys
dest=Path(sys.argv[1])
for nom in ('Volumes','Mobiles','Partie'):
    exe=(dest/(nom+'.exe')).read_bytes()
    pe=int.from_bytes(exe[60:64],'little')
    assert exe[pe:pe+6]==bytes.fromhex('504500006486')
    print(nom,'PE x64',len(exe),'octets')
script="""@echo off
setlocal
cd /d "%~dp0"
echo RICOCHEY C1 - verification des volumes et des collisions sous Windows x64
for %%F in (Volumes Mobiles Partie) do (
    "%%F.exe"
    if errorlevel 1 goto echec
    if not errorlevel 0 goto echec
)
echo Les trois controles sont valides.
pause
exit /b 0
:echec
echo Echec d'un controle.
pause
exit /b 1
"""
(dest/'Controle.cmd').write_bytes(script.replace('\n','\r\n').encode('ascii'))
PY
