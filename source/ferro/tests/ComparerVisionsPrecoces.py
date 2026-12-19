"""Contrôle du mix PCM brut produit par RenduMirages (48 kHz, stéréo)."""
import array
import itertools
import math
from pathlib import Path
import re
import sys
import wave

base, sortie = map(Path, sys.argv[1:])
sortie.mkdir(exist_ok=True, parents=True)
debit = 96000

def lire(nom, mode):
    p = base / f"{nom}-{mode}"
    brut = Path(str(p) + ".f32").read_bytes()
    assert len(brut) == 13 * debit * 4, p
    pcm = array.array("f", brut)
    log = Path(str(p) + ".log").read_text()
    assert "vrais PowerUp : " + ("0" if mode == "non-pris" else "1") in log
    return pcm, re.search(r"transport (\w+)", log)[1]

def rms(seq):
    return math.sqrt(math.fsum(x*x for x in seq)/len(seq))

def db(x):
    return 20 * math.log10(x)

profils, tempo = {}, set()
for nom in ("life", "multi", "bigger"):
    doses = dict((mode, lire(nom, mode)) for mode in
                 ("actif", "sec", "confort", "confort-chaud", "non-pris"))
    tempo.update(t for _, t in doses.values())
    humide, sec = (doses[mode][0] for mode in ("actif", "sec"))
    assert sec == doses["confort"][0]
    assert sec[5*debit:] == doses["confort-chaud"][0][5*debit:]
    assert sec[:debit] == humide[:debit] and sec[10*debit:] == humide[10*debit:]
    assert "période filtrée -0.008…-0.008" in (base / f"{nom}-non-pris.log").read_text()
    assert doses["non-pris"][0] == lire("fog", "non-pris")[0]
    a, b = 2*debit, 5*debit
    delta = array.array("f", (u-v for u,v in zip(humide[a:b], sec[a:b])))
    score = db(rms(delta)/rms(sec[a:b]))
    variation = db(rms(humide[a:b])/rms(sec[a:b]))
    pic = max(map(abs, humide))
    assert score > -12 and abs(variation) < 2 and pic < .45
    print(f"{nom}: effet / fond {score:+.2f} dB, niveau moyen {variation:+.2f} dB, crête {db(pic):+.2f} dBFS")
    profils[nom] = delta, rms(sec[a:b])
    with wave.open(str(sortie / f"AB-{nom}.wav"), "wb") as w:
        w.setparams((2,2,48000,0,"NONE","not compressed"))
        for pcm in (sec, [0]*debit, humide):
            w.writeframes(array.array("h", (round(x*32767) for x in pcm)).tobytes())

for (a,(pa,niv)), (b,(pb,_)) in itertools.combinations(profils.items(), 2):
    distinction = db(rms([u-v for u,v in zip(pa,pb)])/niv)
    print(f"{a}/{b}: différentiel {distinction:+.2f} dB")
    assert distinction > -15
assert len(tempo) == 1
print("Confort et retour bit à bit, aucun effet sans collecte, transport", tempo.pop())
