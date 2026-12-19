"""Contrôle du PCM produit par les vraies collectes rouge/bleu."""
from array import array
import math
from pathlib import Path
import re
import sys

dossier=Path(sys.argv[1])
d={}
phases=set()
N=96000
for genre in ("rouge","bleue"):
    for mode in ("actif","sec","confort"):
        racine=dossier/f"realite-{genre}-{mode}"
        a=array("f")
        a.frombytes(racine.with_suffix(".f32").read_bytes())
        assert len(a)==13*N and all(math.isfinite(x) and abs(x)<1.0 for x in a), racine
        trace=racine.with_suffix(".log").read_text()
        assert "vrais PowerUp : 1" in trace, racine
        phases.add(re.search(r"transport ([0-9a-f]{16})",trace)[1])
        d[genre,mode]=a
    actif,sec,confort=(d[genre,k] for k in ("actif","sec","confort"))
    assert sec==confort and actif[:N]==sec[:N] and actif[11*N:]==sec[11*N:],genre

assert len(phases)==1 and d["rouge","sec"]==d["bleue","sec"]
def ecart(a,b):
    a,b=a[2*N:8*N],b[2*N:8*N]
    return 10*math.log10(sum((v-w)**2 for v,w in zip(a,b))/sum(w*w for w in b))
r,b=d["rouge","actif"],d["bleue","actif"]
scores=[ecart(r,d["rouge","sec"]),ecart(b,d["bleue","sec"]),ecart(r,b)]
assert all(-12 < x < 3 for x in scores),scores
print(f"Rouge/sec {scores[0]:.2f} dB ; bleu/sec {scores[1]:.2f} dB ; rouge/bleu {scores[2]:.2f} dB.")
print("Confort bit à bit sec, avant et après identiques, même transport et pas d'écrêtage.")
