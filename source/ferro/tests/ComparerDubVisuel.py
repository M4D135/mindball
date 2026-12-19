"""Contrôle du Dub visuel au vrai ramassage de la chambre de résonance."""
import sys
import tempfile
from pathlib import Path
from ComparerMirage import pixels
from ComparerRefraction import region
from ComparerTranseVolume import taux


if __name__ == "__main__":
    d = Path(sys.argv[1])
    with tempfile.TemporaryDirectory() as temporaire:
        bmp = str(Path(temporaire)/"image.bmp")
        def lire(angle,phase):
            return pixels(d/f"{angle}-{phase}"/"Pose-Unreal.png",bmp)
        for angle in ("paysage","compact"):
            a,p,t,m,t2,f,c0,c1=(lire(angle,phase) for phase in
                ("avant","pic","temoin","mi-parcours","mi-temoin","fin","confort-sec","confort-actif"))
            assert a==f,(angle,"fin")
            assert c0==c1,(angle,"Confort")
            for cible in ((.5,.5),(.141,.241),(.864,.746)):
                assert region(p,cible,1)==region(t,cible,1),(angle,cible)
                # MSAA/HDR : au-delà du cœur, au plus un dernier bit
                # d'arrondi ; aucun contour déplacé par les parois.
                assert max(abs(x-y) for l,r in zip(region(p,cible,5),region(t,cible,5))
                           for x,y in zip(l,r))<=1,(angle,cible)
            pic,durant=taux(p,t),taux(m,t2)
            assert pic>.20 and durant>.15,(angle,pic,durant)
            print(f"{angle} : Dub distinct sur {pic:.1%} de l'image au pic et {durant:.1%} à 5,4 s ; "
                  "centres des billes, fin et Confort identiques.")
