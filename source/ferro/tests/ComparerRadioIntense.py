"""Comparer les vrais pickups Fog/Glue au pilote, au sec et en Confort."""
from array import array
import math
from pathlib import Path
import re
import sys
import wave

base=Path(sys.argv[1])
N=96000

def lire(kind,mode,fr):
    stem=base/f"{kind}-{mode}-{fr}"
    a=array("f")
    a.frombytes(stem.with_suffix(".f32").read_bytes())
    texte=stem.with_suffix(".log").read_text()
    assert f"vrais PowerUp : {int(mode!='non-pris')}" in texte,stem
    assert len(a)==13*N and all(math.isfinite(x) and abs(x)<1.0 for x in a),stem
    return a,re.search(r"transport ([0-9a-f]{16})",texte)[1]

def db(rapport):
    return 10*math.log10(max(1.e-20,rapport))

def echantillon(a):
    return a[2*N:7*N]

def energie(a):
    return sum(x*x for x in a)

def distance(a,b):
    return db(energie(v-w for v,w in zip(a,b))/energie(b))

def largeur(a):
    return db(energie(a[i]-a[i+1] for i in range(0,len(a),2))/
              energie(a[i]+a[i+1] for i in range(0,len(a),2)))

def wav(sortie,a,b):
    extraits=b[2*N:7*N]+array("f",[0])*int(.35*N)+a[2*N:7*N]
    pcm=array("h",(round(s*32767) for s in extraits))
    if sys.byteorder!="little":pcm.byteswap()
    with wave.open(str(sortie),"wb") as w:
        w.setparams((2,2,N//2,0,"NONE","not compressed"))
        w.writeframes(pcm.tobytes())

phases=set()
a_b={}
for kind in ("fog","glue"):
    version,temoin=(lire(kind,"actif",f) for f in ("version","temoin"))
    sec=lire(kind,"sec","temoin")
    confort=lire(kind,"confort","version")
    a,b,c=version[0],temoin[0],sec[0]
    phases.update(x[1] for x in (version,temoin,sec,confort))
    assert confort==sec==lire(kind,"sec","version"),kind
    assert a[:N]==c[:N] and a[11*N:]==c[11*N:],kind
    assert lire(kind,"non-pris","temoin")==lire(kind,"non-pris","version"),kind
    chaud,phase=lire(kind,"confort-chaud","version")
    phases.add(phase)
    assert chaud[:5*N]==a[:5*N] and chaud[5*N:]==c[5*N:],kind
    va,vb=echantillon(a),echantillon(b)
    changement=distance(va,vb)
    delta=db(energie(va)/energie(vb))
    ecarte=largeur(va)-largeur(vb)
    service=db(energie(a[3*N:round(3.1*N)])/energie(b[3*N:round(3.1*N)]))
    assert -9.<changement<0. and -.85<delta<.85 and ecarte>2.5 and abs(service)<.75,kind
    print(f"{kind:4}: A/B {changement:+.2f} dB ; énergie {delta:+.2f} dB ; "
          f"différentiel stéréo {ecarte:+.2f} dB ; service {service:+.2f} dB ; "
          f"crête {db(max(map(abs,b))**2):.2f} → {db(max(map(abs,a))**2):.2f} dBFS.")
    a_b[kind]=va,vb
    wav(base/f"AB-{kind}.wav",a,b)

amplitude=distance(a_b["fog"][0],a_b["glue"][0])-distance(a_b["fog"][1],a_b["glue"][1])
assert amplitude>.35,amplitude
for kind in ("ganja","slow","fast"):
    assert lire(kind,"actif","version")==lire(kind,"actif","temoin"),kind
assert len(phases)==1
print(f"Fog/Glue éloignés de {amplitude:+.2f} dB. Transport {phases.pop()} identique.")
print("Avant/après exacts, Confort à chaud exact dès le premier échantillon, aucun effet non pris.")
print("Ganja/dub, Slow et Fast bit à bit inchangés.")
