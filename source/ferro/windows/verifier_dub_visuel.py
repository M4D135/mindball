"""Nappes vertes, animation et retour exact dans la Chambre de résonance."""
from pathlib import Path
import sys
from comparer_captures import lire
d=Path(sys.argv[1])
for fmt in ("Compact","Paysage"):
    def image(phase):
        return lire(d/f"DubVisuel-{fmt}-{phase}.bmp")
    repos=image("Repos")
    assert repos==image("Fin"),(fmt,"Fin")
    assert image("Confort-Temoin")==image("Confort-Vert"),(fmt,"Confort")
    temoin,vert,phase=(image(p) for p in ("Temoin","Vert","Phase"))
    w,h=vert[0]
    assert temoin[0]==phase[0]==(w,h)
    def variation(a,b):
        return sum(max(abs(a[i]-b[i]),abs(a[i+1]-b[i+1]),abs(a[i+2]-b[i+2]))>=18
                   for i in range(0,len(a),3))/(w*h)
    v=variation(temoin[1],vert[1]);anime=variation(vert[1],phase[1])
    biais=(2*sum(vert[1][1::3])-sum(vert[1][::3])-sum(vert[1][2::3]))/(w*h)
    assert v>.08 and anime>.03 and biais>5,(fmt,v,anime,biais)
    print(f"Vert Dub {fmt}: {v:.1%} de pixels changent, phase {anime:.1%}, biais vert {biais:+.1f}; Fin et Confort exacts.")
