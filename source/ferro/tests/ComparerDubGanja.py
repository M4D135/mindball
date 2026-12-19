"""Contrôle du mixeur après le vrai Slow : normal, variante et Confort."""
from array import array
import math
from pathlib import Path
import re
import sys
import wave

base, sortie = map(Path, sys.argv[1:3])
sortie.mkdir(exist_ok=True, parents=True)
hz, rate = 48000, 96000

def lire(nom):
    a = array("f")
    a.frombytes((base/(nom+".f32")).read_bytes())
    assert len(a) == 13*rate and all(math.isfinite(x) and abs(x) < 1 for x in a), nom
    texte = (base/(nom+".log")).read_text(encoding="utf-8")
    assert "vrais PowerUp : 1" in texte, nom
    return a, re.search(r"transport ([0-9a-f]{16})",texte)[1]

def wav(nom,a):
    echantillons=array("h",(round(x*32767) for x in a))
    if sys.byteorder!="little":
        echantillons.byteswap()
    with wave.open(str(sortie/(nom+".wav")),"wb") as w:
        w.setparams((2,2,hz,0,"NONE","not compressed"))
        w.writeframes(echantillons.tobytes())

a,tempo=lire("slow-actif")
b,tempo_dub=lire("slow-dub")
sec,tempo_sec=lire("slow-sec")
calme,tempo_confort=lire("slow-dub-confort")
assert tempo==tempo_dub==tempo_sec==tempo_confort
assert calme==sec and b[:rate]==a[:rate] and b[11*rate:]==a[11*rate:]
assert lire("fog-actif")==lire("fog-dub"),"Le mode Ganja ne doit jamais détourner un autre type."
ganja,tempo_ganja=lire("ganja-actif")
ganja_confort,tempo_ganja_confort=lire("ganja-confort")
assert tempo_ganja==tempo_ganja_confort==tempo
assert ganja==b and ganja_confort==sec, "La variante doit venir de la vraie collecte Ganja."
diff=sum((v-w)**2 for v,w in zip(a[2*rate:8*rate],b[2*rate:8*rate]))
sec2=sum(v*v for v in a[2*rate:8*rate])
signal=10*math.log10(diff/sec2)
assert -20.<signal<3.,signal
pointe=max(map(abs,b))
print(f"Slow / vraie Ganja : changement {signal:.2f} dB relatif, crête {20*math.log10(pointe):.2f} dBFS.")
print(f"Transport identique {tempo}, Confort exact au sec, Fog inchangé, retour sans résidu.")
silence=array("f",[0])*int(.35*rate)
wav("Slow-classique",a);wav("Slow-ganja",b)
wav("AB-Slow-classique-puis-Ganja",a[2*rate:7*rate]+silence+b[2*rate:7*rate])
