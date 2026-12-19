"""Comparer le vrai mixage de la transmission en Salle relais et son témoin."""
from array import array
import math
from pathlib import Path
import re
import sys
import wave

base=Path(sys.argv[1])
N=96000

def lire(nom):
    pcm=array("f")
    pcm.frombytes((base/f"{nom}.f32").read_bytes())
    trace=(base/f"{nom}.log").read_text()
    assert len(pcm)==17*N and all(math.isfinite(x) and abs(x)<1 for x in pcm),nom
    assert "franchissement" in trace or "collecte" in trace,trace
    return pcm,re.findall(r"(?:transport|trajectoire)=([0-9a-f]{16})",trace)

a,preuve=lire("actif")
b,temoin=lire("temoin")
assert len(preuve)==2 and preuve==temoin
assert a[:3*N]==b[:3*N] and a[11*N:]==b[11*N:]
debut=next(i for i,(l,r) in enumerate(zip(a,b)) if l!=r)
fin=len(a)-1-next(i for i,(l,r) in enumerate(zip(reversed(a),reversed(b))) if l!=r)
assert 3*N<debut<4*N and 9*N<fin<11*N
x,y=a[5*N:8*N],b[5*N:8*N]
db=10*math.log10(sum((l-r)**2 for l,r in zip(x,y))/sum(r*r for r in y))
assert -9.<db<4.
print(f"Différence audible relative {db:+.2f} dB ; premier/dernier écart {debut/N:.3f}/{fin/N:.3f} s.")
print("Transport et trajectoire identiques ; avant/après PCM exact ; aucun écrêtage.")

# Un même extrait avec témoin puis candidat, sans normaliseur.
nom=base/"AB-Salle-relais.wav"
pcm=array("h",(round(s*32767) for s in b[2*N:11*N]+array("f",[0])*int(.35*N)+a[2*N:11*N]))
if sys.byteorder!="little":pcm.byteswap()
with wave.open(str(nom),"wb") as w:
    w.setparams((2,2,N//2,0,"NONE","not compressed"))
    w.writeframes(pcm.tobytes())
