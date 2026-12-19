"""Décodage RGBE de la SkyLight source, en RGBA16F linéaire (sans tonemapping)."""
from pathlib import Path
import math
import struct
import sys

def convertir(entree, sortie):
    af = struct.Struct("<4e")
    with entree.open("rb") as f, sortie.open("wb") as o:
        if f.readline().strip() != b"#?RADIANCE":
            raise ValueError("Signature Radiance absente")
        header = []
        while True:
            l = f.readline()
            if not l:
                raise ValueError("En-tête tronqué")
            if not l.strip():
                break
            header.append(l.strip())
        if b"FORMAT=32-bit_rle_rgbe" not in header:
            raise ValueError("Format RGBE inattendu")
        s, h, t, w = f.readline().split()
        w,h = int(w),int(h)
        if s!=b"-Y" or t!=b"+X" or not 8<=w<=8192 or not 1<=h<=4096:
            raise ValueError("Orientation Radiance inattendue")
        o.write(struct.pack("<II",w,h))
        maximum=0.
        debut=f.tell()
        f.seek(0,2)
        longueur=f.tell()-debut
        f.seek(debut)
        brut=longueur==4*w*h and f.peek(4)[:4]!=bytes((2,2,w>>8,w&255))
        for _ in range(h):
            if brut:
                pixels=f.read(4*w)
                if len(pixels)!=4*w:raise ValueError("Balayage RGBE brut tronqué")
                plans=[pixels[c::4] for c in range(4)]
            else:
                ligne = f.read(4)
                if ligne != bytes((2,2,w>>8,w&255)):
                    raise ValueError("Balayage Radiance tronqué ou non RLE")
                plans=[]
                for _ in range(4):
                    plan = bytearray()
                    while len(plan) < w:
                        n=f.read(1)
                        if not n or n[0]==0: raise ValueError("Segment RGBE tronqué")
                        count = n[0]-128 if n[0]>128 else n[0]
                        data=f.read(1 if n[0]>128 else count)
                        if len(data)!=(1 if n[0]>128 else count) or len(plan)+count>w:
                            raise ValueError("Segment RGBE hors limites")
                        plan.extend(data*count if n[0]>128 else data)
                    plans.append(plan)
            # RGBE encodes radiance, not RGB display values.
            ligne_out=bytearray()
            for r,g,b,e in zip(*plans):
                k=math.ldexp(1.,e-136) if e else 0.
                maximum=max(maximum,max(r,g,b)*k)
                ligne_out.extend(af.pack(min(r*k,65504),min(g*k,65504),min(b*k,65504),1.))
            o.write(ligne_out)
        if f.read(1):
            raise ValueError("Résidu Radiance non pris en charge")
    print(f"SkyLight Unreal : {w} × {h} ; radiance maximale {maximum:.2f}")

if __name__=="__main__":
    convertir(*(Path(a) for a in sys.argv[1:]))
