"""Contraste sur la face du seul obstacle, hors silhouette ; contrôles négatifs exacts."""
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from comparer_captures import lire
d=Path(sys.argv[1])
journal=(d/"banc.log").read_text(encoding="utf-8")
assert "COMPARE-WARP terminer" in journal and "ECHEC" not in journal
for fmt,expected in (("Compact",(440,680)),("Paysage",(1100,690))):
    def vue(version,phase):
        taille, pixels = lire(d/f"{version}-{fmt}-{phase}.bmp")
        assert taille==expected, (fmt,taille)
        return pixels
    a,b,omis=vue("A","Actif"),vue("B","Actif"),vue("A","Omis")
    for p in ("Avant","Fin","Confort"):
        assert vue("A",p)==vue("B",p),(fmt,p,"doit être RGB bit-exact")
    def delta(p,q,i):
        j=3*i
        return max(abs(p[j+c]-q[j+c]) for c in range(3))
    width,height=expected
    masque0=bytearray(delta(a,omis,i)>=12 for i in range(width*height))
    # Garder le noyau visible, sans l'anticrénelage du contour. L'occlusion
    # ou un dessin absent ne peuvent pas produire un faux résultat positif.
    masque=[i for i in range(2*width,len(masque0)-2*width) if masque0[i]
        and 2 <= i%width < width-2
        and all(masque0[i+j+k*width] for j,k in ((2,0),(-2,0),(0,2),(0,-2)))]
    assert len(masque)>=100,(fmt,"vraie face trop peu visible",len(masque))
    touches=sum(delta(a,b,i)>=28 for i in masque)
    print(f"{fmt} : {touches}/{len(masque)} pixels de face = {100*touches/len(masque):.3f}% à >=28 ; avant, fin, Confort exacts.")
    assert touches*100 >= len(masque),(fmt,"contraste de face inférieur à 1 %")
print("Visualisé sur WARP logiciel ; aucune mesure de FPS ou de coût GPU réel.")
