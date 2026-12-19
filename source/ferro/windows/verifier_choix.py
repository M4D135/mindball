"""Choix exclusif Win32 : relief, palette et retour au repos."""
from pathlib import Path
import sys
from comparer_captures import lire
d = Path(sys.argv[1])
for fmt in ("Compact","Paysage"):
    for nom,signe in (("Rouge",1),("Bleu",-1)):
        def image(phase):
            return lire(d/f"Choix-{fmt}-{nom}-{phase}.bmp")
        temoin=image("Temoin")
        assert image("Fin")==temoin,(fmt,nom,"Fin")
        assert image("Confort-Actif")==image("Confort-Temoin"),(fmt,nom,"Confort")
        w,h=temoin[0]
        volume,vision=image("Volume"),image("Vision")
        assert volume[0]==vision[0]==(w,h)
        def variation(a,b):
            return sum(max(abs(a[i]-b[i]),abs(a[i+1]-b[i+1]),abs(a[i+2]-b[i+2]))>=28
                       for i in range(0,len(a),3))/(w*h)
        v=variation(volume[1],temoin[1]);p=variation(vision[1],volume[1])
        def biais(pixels):
            return (sum(pixels[::3])-sum(pixels[2::3]))/(w*h)
        couleur=biais(vision[1])-biais(volume[1])
        assert v>.08 and p>.025 and signe*couleur>5,(fmt,nom,v,p,couleur)
        print(f"Choix {fmt}/{nom}: {v:.1%} volume, {p:.1%} palette, biais rouge-bleu {couleur:+.2f}; Fin et Confort exacts.")
