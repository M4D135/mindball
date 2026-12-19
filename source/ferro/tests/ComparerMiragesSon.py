"""Lecture et comparaison des PCM float32 produits par RenduMirages."""
from array import array
import math
from pathlib import Path
import sys
import wave

base, sortie = map(Path, sys.argv[1:3])
sortie.mkdir(exist_ok=True, parents=True)
hz, rate = 48000, 96000

def lire(nom):
    a = array("f")
    a.frombytes((base / (nom + ".f32")).read_bytes())
    assert len(a) == 13*rate and all(math.isfinite(x) and abs(x) < 1.0 for x in a), nom
    return a

def db(e):
    return 10*math.log10(max(1.e-20,e))

def mesure(t, a, lo, hi):
    u,v=t[round(lo*rate):round(hi*rate)],a[round(lo*rate):round(hi*rate)]
    retour=sum(x*x for x in u)
    assert retour > 0
    return db(sum((x-y)**2 for x,y in zip(u,v))/retour), db(sum(x*x for x in v)/retour)

def wav(nom, pcm):
    # Aucun renormaliseur : le test permet d'entendre le niveau réel.
    s=array("h",(int(round(x*32767)) for x in pcm))
    if sys.byteorder!="little":
        s.byteswap()
    with wave.open(str(sortie/(nom+".wav")),"wb") as w:
        w.setparams((2,2,hz,0,"NONE","not compressed"))
        w.writeframes(s.tobytes())

profils={}
for k in ("fog","slow","fast"):
    sec,actif,confort=(lire(f"{k}-{mode}") for mode in ("sec","actif","confort"))
    assert confort==sec and actif[:rate]==sec[:rate] and actif[11*rate:]==sec[11*rate:], k
    dist,gain=mesure(sec,actif,2,7)
    assert -8.<dist<-1.0 and -4.25<gain<1., (k,dist,gain)
    _,cue=mesure(sec,actif,3,3.10)
    assert -1.5<cue<1.5, (k,cue)
    pointe=max(map(abs,actif))
    portions=[i for i in range(len(actif)) if abs(actif[i]-sec[i])>.001]
    temps=(portions[-1]-portions[0])/rate
    assert 5.<temps<10, (k,temps)
    print(f"{k}: durée perceptible au seuil PCM 0,001 {temps:.2f} s ; "
          f"différence {dist:.2f} dB ; niveau {gain:+.2f} dB ; repère service {cue:+.2f} dB ; "
          f"crête {db(pointe*pointe):.2f} dBFS ; Confort/avant/après exacts.")
    profils[k]=actif
    wav(f"{k}-sec",sec);wav(f"{k}-actif",actif)
    temoin=base/f"{k}-ancien.f32"
    if temoin.exists():
        ancien=lire(f"{k}-ancien")
        avant,_=mesure(sec,ancien,2,7)
        assert dist>avant+.45,(k,dist,avant)
        print(f"  Pilote 31 : écart sec {avant:.2f} dB → {dist:.2f} dB.")
        wav(f"{k}-pilote31",ancien)
    # Trois extraits à la même phase musicale, séparés par un silence court.
    extrait=lambda piste:piste[2*rate:6*rate]
    silence=array("f",[0])*int(.35*rate)
    wav(f"AB-{k}",(extrait(lire(f"{k}-ancien")) if temoin.exists() else extrait(sec))+silence+extrait(actif))
for x,y in (("fog","slow"),("fog","fast"),("fast","slow")):
    dist,_=mesure(profils[x],profils[y],2,7)
    assert dist>-6.,(x,y,dist)
    print(f"Signatures {x}/{y} distinctes : {dist:.2f} dB.")
