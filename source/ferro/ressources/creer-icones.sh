#!/usr/bin/env bash
# Source unique : le dessin sRGB en Swift. Les deux ressources compilées sont
# versionnées pour éviter un outil graphique ou le compilateur Swift en CI.
set -euo pipefail
f="$(cd "$(dirname "$0")" && pwd)"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
xcrun swift "$f/dessiner-icone.swift" "$d/PNG"
mkdir "$d/Mindball.iconset"
for n in 16 32 128 256 512; do
    cp "$d/PNG/$n.png" "$d/Mindball.iconset/icon_${n}x${n}.png"
    cp "$d/PNG/$((n*2)).png" "$d/Mindball.iconset/icon_${n}x${n}@2x.png"
done
iconutil -c icns "$d/Mindball.iconset" -o "$d/Mindball.icns"
python3 - "$d/PNG" "$d/Mindball.ico" <<'PY'
from pathlib import Path
import struct
import sys
noms=(16,24,32,48,64,96,128,256)
source=Path(sys.argv[1])
donnees=[(source/f'{n}.png').read_bytes() for n in noms]
en_tete=struct.pack('<HHH',0,1,len(noms))
offset=6+16*len(noms)
for n,data in zip(noms,donnees):
    en_tete+=struct.pack('<BBBBHHII',n%256,n%256,0,0,1,32,len(data),offset)
    offset+=len(data)
Path(sys.argv[2]).write_bytes(en_tete+b''.join(donnees))
PY
cp "$d/Mindball.icns" "$f/"
cp "$d/Mindball.ico" "$f/../windows/"
