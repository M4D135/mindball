"""L'effet HDR doit être visible, mais les vrais repères du jeu restent exacts."""
from pathlib import Path
import math
import sys
from comparer_captures import lire
d=Path(sys.argv[1])
prefixe=sys.argv[2] if len(sys.argv)>2 else "Refraction"
for fmt in ("Compact","Paysage"):
    def image(phase):
        return lire(d/f"{prefixe}-{fmt}-{phase}.bmp")
    volume=image("Volume-seul")
    actif=image("Actif")
    assert image("Confort-Actif")==image("Confort-Temoin"),(fmt,"Confort")
    w,h=volume[0]
    assert actif[0]==(w,h)
    groupes={g:[] for g in ("bille","cadre","sas")}
    for ligne in (d/f"{prefixe}-{fmt}-Masques.txt").read_text().splitlines():
        type_,*boite=ligne.split()
        groupes[type_].append(tuple(map(float,boite)))
    assert all(groupes.values()),(fmt,groupes)
    a,b=volume[1],actif[1]
    proteges={g:0 for g in ("centre",*groupes)}
    pertes={g:0 for g in proteges}
    visibles=0
    for y in range(h):
        v=(y+.5)/h
        for x in range(w):
            u=(x+.5)/w
            i=3*(y*w+x)
            ok=(a[i]!=b[i] or a[i+1]!=b[i+1] or a[i+2]!=b[i+2])
            if ok:
                visibles+=max(abs(a[i]-b[i]),abs(a[i+1]-b[i+1]),abs(a[i+2]-b[i+2]))>=12
            inside={"centre": ((u-.5)*1.05)**2+(v-.5)**2<.285**2}
            for genre,regions in groupes.items():
                bloque=False
                for cx,cy,rw,rh in regions:
                    dx,dy=abs(u-cx),abs(v-cy)
                    if genre=="bille":
                        bloque=(dx*1.15)**2+dy**2<(rw-.004)**2
                    elif genre=="cadre":
                        bloque=abs(max(dx-rw,dy-rh))<.014
                    else:
                        bloque=max(dx-rw,dy-rh)<-.004
                    if bloque:break
                inside[genre]=bloque
            for genre,est in inside.items():
                if est:
                    proteges[genre]+=1;pertes[genre]+=ok
    assert min(proteges.values())>100 and not any(pertes.values()),(fmt,proteges,pertes)
    assert visibles>w*h*.015,(fmt,visibles,w*h)
    print(f"{prefixe} {fmt}: {visibles} pixels périphériques modifiés à 12/255, zones exactes {proteges}, Confort exact.")
