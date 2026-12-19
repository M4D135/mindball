"""Contrôle du voile périphérique sans confondre avec la déformation 3D."""
import math
import sys
import tempfile
from pathlib import Path
from ComparerMirage import pixels


def stats(a, b):
    w, h, la = a
    assert (w, h) == b[:2]
    forts = dehors = 0
    for y, (l, r) in enumerate(zip(la, b[2])):
        for x in range(w):
            rho = math.hypot((x/w-.5)*1.05, y/h-.5)
            if rho >= .39:
                dehors += 1
                forts += max(abs(l[x*3+j]-r[x*3+j]) for j in (0,1,2))>=32
    return forts/dehors


def region(a, xy, r):
    w, h, lignes = a
    x, y = round(w*xy[0]), round(h*xy[1])
    return tuple(lignes[j][(x-r)*3:(x+r+1)*3] for j in range(y-r,y+r+1))


def sas_central(a):
    w, h, lignes = a
    return tuple(lignes[y][int(.375*w)*3:int(.620*w)*3]
                 for y in range(int(.32*h),int(.65*h)))


def difference_signee(a, b):
    # La palette 3D n'est pas la même pour les deux capsules ;
    # soustraire leur propre témoin avant de comparer la réfraction.
    return a[:2]+(tuple(bytes(max(0,min(255,128+x-y)) for x,y in zip(l,r))
                       for l,r in zip(a[2],b[2])),)


if __name__ == "__main__":
    d = Path(sys.argv[1])
    with tempfile.TemporaryDirectory() as temporaire:
        bmp = str(Path(temporaire)/"image.bmp")
        def lire(angle,capsule,phase):
            return pixels(d/f"{angle}-{capsule}-{phase}"/"Pose-Unreal.png",bmp)
        for angle in ("paysage","rasant"):
            assert lire(angle,"glue","confort-sec")==lire(angle,"glue","confort-actif")
            signatures={}
            for capsule in ("glue","fog"):
                a,v,t,f=(lire(angle,capsule,p) for p in ("avant","pic","temoin","fin"))
                assert a==f,(angle,capsule,"retour")
                for cible in ((.5,.5),(.141,.241),(.864,.746)):
                    assert region(v,cible,8)==region(t,cible,8),(angle,capsule,cible)
                assert sas_central(v)==sas_central(t),(angle,capsule,"sas")
                signatures[capsule]=difference_signee(v,t)
                taux=stats(v,t)
                assert taux>.07,(angle,capsule,taux)
                print(f"{angle}/{capsule} : {taux:.1%} de la bordure modifiée ; billes, axe, sas et retour exacts.")
            distinct=stats(signatures["glue"],signatures["fog"])
            assert distinct>.08,(angle,distinct)
            print(f"{angle} : les signatures optiques diffèrent sur {distinct:.1%} de la bordure.")
