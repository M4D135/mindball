"""Contrôle du champ de sommets à palette égale dans Direct3D."""
from pathlib import Path
import sys
from comparer_captures import lire
d=Path(sys.argv[1])
for fmt in ("Compact","Paysage"):
    for nom in ("Bigger","Slow"):
        def image(phase):
            return lire(d/f"Transe-{fmt}-{nom}-{phase}.bmp")
        temoin=image("Temoin")
        fin=image("Fin")
        ca,ct=image("Confort-Actif"),image("Confort-Temoin")
        assert fin==temoin, (fmt,nom,"Fin",sum(a!=b for a,b in zip(fin[1],temoin[1])))
        assert ca==ct, (fmt,nom,"Confort",sum(a!=b for a,b in zip(ca[1],ct[1])))
        w,h=temoin[0]
        def compter(a,b):
            return sum(max(abs(x-y) for x,y in zip(a[i:i+3],b[i:i+3]))>=28 for i in range(0,len(a),3))
        volume=image("Volume")
        teinte=image("Teinte")
        n=compter(volume[1],temoin[1]);m=compter(teinte[1],temoin[1])
        couleur=compter(teinte[1],volume[1])
        assert n>w*h*.08 and m>w*h*.08 and couleur>w*h*.025,(fmt,nom,n,m,couleur)
        print(f"Transe {fmt}/{nom}: {n/(w*h):.1%} volume, {m/(w*h):.1%} volume+palette, "
              f"{couleur/(w*h):.1%} palette seule à 28/255; Fin et Confort exacts.")
