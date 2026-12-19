"""Comparer le vrai relief et la scène composée à la version précédente."""
from pathlib import Path
import sys
from comparer_captures import lire
d=Path(sys.argv[1])
for fmt in ("Compact","Paysage"):
    for nom in ("Conte","Brume"):
        def image(phase):
            return lire(d/f"TranseForte-{nom}-{fmt}-{phase}.bmp")
        assert image("Confort-Temoin")==image("Confort-Forte"),(fmt,nom,"Confort")
        def variation(phase):
            dim,a=image(phase+"-Temoin")
            dim2,b=image(phase+"-Forte")
            assert dim==dim2
            n=len(a)//3
            assert len(a)==len(b)==3*dim[0]*dim[1]
            return sum(max(abs(a[i]-b[i]),abs(a[i+1]-b[i+1]),abs(a[i+2]-b[i+2]))>=12
                       for i in range(0,len(a),3))/n
        volume=variation("Peau");compose=variation("Refraction")
        assert volume>.08 and compose>.08,(fmt,nom,volume,compose)
        print(f"Transe forte {fmt}/{nom}: {volume:.1%} peau seule, {compose:.1%} avec réfraction (12/255), Confort exact.")
