"""Diagnostic par contributions croisées du vrai shader ; pas un gate de promotion."""
import math
import sys
import struct
from pathlib import Path
from comparer_captures import lire

racine = Path(sys.argv[1])
cibles = [(331,204),(768,204),(769,204),(769,216)]

def lire_hdr(p):
    data = p.read_bytes()
    w, h = struct.unpack_from("<II", data)
    assert w*h*8+8 == len(data), p
    def lire(x,y):
        return struct.unpack_from("<4e", data, 8+(y*w+x)*8)[:3]
    return (w,h), lire

def footprint(size, dst, x,y):
    px=(x+.5)*size[0]/dst[0]-.5
    py=(y+.5)*size[1]/dst[1]-.5
    xs=[max(0,min(size[0]-1,i)) for i in [math.floor(px),math.floor(px)+1]]
    ys=[max(0,min(size[1]-1,i)) for i in [math.floor(py),math.floor(py)+1]]
    return [(u,v) for v in ys for u in xs]

for nom in ("Observatoire","Vortex"):
    dim, a = lire(racine/f"{nom}-temoin.bmp")
    _, b = lire(racine/f"{nom}-candidat.bmp")
    images={}
    for mode in ("AA","AB","BA","BB"):
        taille, images[mode] = lire(racine/f"{nom}-{mode}.bmp")
        assert taille==dim
    # Sans ce contrôle, les ressources croisées ne prouvent rien sur le run initial.
    assert images["AA"]==a and images["BB"]==b, f"{nom}: recomposition non fidèle"
    w,h=dim
    hdr={k:[lire_hdr(racine/f"{nom}-{ab}-{k}.rgba16f") for ab in "AB"] for k in ("scene","halo")}
    print(f"{nom}: relances AA et BB identiques aux captures normales, aucun réglage changé.")
    for x,y in cibles:
        i=(y*w+x)*3
        rgba={m:tuple(images[m][i:i+3]) for m in images}
        values={}
        for k,((sz,ref),(s2,alt)) in hdr.items():
            assert sz==s2
            coord=(x,y) if k=="scene" else footprint(sz,dim,x,y)
            points=[coord] if k=="scene" else coord
            values[k]=[(p,ref(*p),alt(*p)) for p in points]
        print(x,y,"RGB",rgba,"HDR",values)
