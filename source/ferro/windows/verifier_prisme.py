"""Prisme Fog authored : retour au témoin à la fin, Confort intact."""
from pathlib import Path
import sys
from comparer_captures import lire
d = Path(sys.argv[1])
for fmt in ("Compact", "Paysage"):
    def image(phase):
        return lire(d / f"Prisme-{fmt}-{phase}.bmp")
    temoin = image("Temoin")
    assert image("Fin") == temoin, (fmt,"Fin")
    assert image("Confort-Actif") == image("Confort-Temoin"), (fmt,"Confort")
    w,h = temoin[0]
    actif = image("Actif")
    assert actif[0] == (w,h)
    a,b = actif[1],temoin[1]
    n = sum(max(abs(x-y) for x,y in zip(a[i:i+3],b[i:i+3])) >= 28 for i in range(0,len(a),3))
    assert n > w*h*.08, (fmt,n,w*h)
    print(f"Prisme {fmt}: {n/(w*h):.1%} pixels différents à 28/255; Fin et Confort exacts.")
