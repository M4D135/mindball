"""Planche CPU (pas une capture de jeu). Dessine le maillage FERRO exporté."""
from math import sqrt, exp
from pathlib import Path
import struct
import sys
import zlib

expf, sortie=map(Path,sys.argv[1:3])
data=[]
for ligne in expf.read_text().splitlines():
    m,*v=ligne.split()
    data.append((int(m),*(float(a) for a in v)))
triangles=[data[i:i+3] for i in range(0,len(data),3)]
W,H=1010,490

def add(a,b):return tuple(x+y for x,y in zip(a,b))
def sub(a,b):return tuple(x-y for x,y in zip(a,b))
def mul(a,f):return tuple(x*f for x in a)
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def unit(a):return mul(a,1/sqrt(dot(a,a)))

def png(path,w,h,pix):
    def chunk(n,d):
        return struct.pack(">I",len(d))+n+d+struct.pack(">I",zlib.crc32(n+d))
    lignes=b"".join(b"\0"+pix[r*w*3:(r+1)*w*3] for r in range(h))
    path.write_bytes(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">2I5B",w,h,8,2,0,0,0))
                     +chunk(b"IDAT",zlib.compress(lignes))+chunk(b"IEND",b""))

palette=((.72,.77,.78),(.18,.27,.34),(.025,.037,.048),(1.,.34,.075),
         (.11,.23,.27),(.29,.084,.043),(.12,.45,.58))
pix=bytearray(W*H*3)
for j in range(H):
    for i in range(W):
        x=(i%(W//2))/(W//2)-.5
        a=exp(-((j/H-.5)**2*5+2.9*x*x))
        g=(.3 if i==W//2 else 1.0)*a
        pix[(j*W+i)*3:(j*W+i)*3+3]=bytes((round(9+20*g),round(14+32*g),round(26+45*g)))
zbuf=[0.]*(W*H)
vision=[-1]*(W*H)

def vue(oeil,ofs):
    droite=unit(cross(unit(mul(oeil,-1)),(0,-1,0)))
    avant=unit(mul(oeil,-1))
    haut=cross(droite,avant)
    def proj(p):
        r=sub(p,oeil)
        dpi=1/dot(r,avant)
        return (ofs+W*.25+650*dpi*dot(r,droite),H*.49-650*dpi*dot(r,haut),dpi)
    def couleur(m,n,r):
        soleil=unit((-0.57,-0.75,.34))
        brillant=unit(add(soleil,unit(sub(oeil,r))))
        diffus=max(0.,dot(n,soleil))
        reflet=max(0.,dot(n,brillant))**(18 if m in (1,5,6) else 38)
        k=.36+diffus*.80+max(0.,n[2])*.11
        return [min(255,round((x*k+.225*reflet)**.84*255)) for x in palette[m]]
    def dessin(tri,verre):
        m=tri[0][0]
        if (m==6)!=verre:return
        p=[v[1:4] for v in tri]
        n=tri[0][4:7]
        if dot(n,sub(oeil,p[0]))<=0:return
        a,b,c=map(proj,p)
        det=(b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1])
        if abs(det)<.01:return
        ix0=max(ofs,int(min(q[0] for q in (a,b,c))));iy0=max(0,int(min(q[1] for q in (a,b,c))))
        ix1=min(ofs+W//2,int(max(q[0] for q in (a,b,c)))+1);iy1=min(H,int(max(q[1] for q in (a,b,c)))+1)
        r0,r1,r2=[couleur(m,v[4:7],v[1:4]) for v in tri]
        for y in range(iy0,iy1):
            for x in range(ix0,ix1):
                u=((x+.5-a[0])*(c[1]-a[1])-(y+.5-a[1])*(c[0]-a[0]))/det
                v=((b[0]-a[0])*(y+.5-a[1])-(b[1]-a[1])*(x+.5-a[0]))/det
                if u<0 or v<0 or u+v>1:continue
                z=a[2]+u*(b[2]-a[2])+v*(c[2]-a[2])
                k=y*W+x
                if z<=zbuf[k]:continue
                rgb=[round((1-u-v)*r0[h]+u*r1[h]+v*r2[h]) for h in range(3)]
                if verre:
                    angle=max(0.,dot(n,unit(sub(oeil,p[0]))))
                    alpha=.14+.25*(1.-angle)**2
                    for h in range(3):pix[k*3+h]=round(pix[k*3+h]*(1-alpha)+rgb[h]*alpha)
                else:
                    zbuf[k]=z;vision[k]=m
                    pix[k*3:k*3+3]=bytes(rgb)
    for passe in (False,True):
        for tri in triangles:dessin(tri,passe)

vue((185.,-142.,275.),0)
vue((-222.,-133.,-247.),W//2)
for i in range(2):
    zone=[vision[j*W+k] for j in range(H) for k in range(i*W//2,(i+1)*W//2)]
    compte=[zone.count(m) for m in range(6)]
    print(("Avant trois-quarts","Arrière trois-quarts")[i],": pixels opaques",compte)
    assert compte[0]>7000 and compte[1]>2000 and compte[3]>130
    if i==0:assert compte[4]>250 and compte[5]>120,compte
png(sortie,W,H,pix)
