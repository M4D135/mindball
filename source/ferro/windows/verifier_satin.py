"""Vérification stricte de cinq paires D3D11 WARP à scène commune."""
from hashlib import sha256
from pathlib import Path
import struct
import sys


def bmp(fichier):
    data = fichier.read_bytes()
    start, = struct.unpack_from("<I", data, 10)
    w, h, plans, bits, compression = struct.unpack_from("<iiHHI", data, 18)
    assert data[:2] == b"BM" and plans == 1 and bits == 32 and compression == 0
    assert (w, h) == (956, -440)
    return w, -h, data[start:]


d = Path(sys.argv[1])
phase = {}
for nom in ("ouverte", "retrecie", "normal", "confort", "confort-retrecie"):
    a, b = [bmp(d/f"{nom}-{v}.bmp") for v in ("temoin", "candidat")]
    assert a[:2] == b[:2]
    phase[nom] = sha256(a[2]).hexdigest()
    w, h = a[:2]
    assert len(a[2]) == len(b[2]) == 4*w*h
    dxy = []
    for k in range(w*h):
        i = k*4
        diff = max(abs(a[2][i+j]-b[2][i+j]) for j in range(3))
        if diff:
            y, x = divmod(k, w)
            dxy.append((x, y, diff))
    forts = [(x,y) for x,y,diff in dxy if diff >= 8]
    print(f"{nom} : {len(dxy)} pixels changent, dont {len(forts)} >=8/255.")
    if nom in ("normal", "confort", "confort-retrecie"):
        assert a[2] == b[2], f"Le témoin strict a changé : {nom}"
    else:
        assert len(forts) > 250, f"Contraste non prouvé : {nom}"
        xs, ys = zip(*forts)
        print(f"Zone d'effet : x={min(xs)}..{max(xs)} y={min(ys)}..{max(ys)}")
assert phase["ouverte"] != phase["retrecie"]
