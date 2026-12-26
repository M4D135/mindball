#!/usr/bin/env python3
"""Exporte les 3 coquilles du GLB Bumper vérifiées et leur hiérarchie de triangles."""
from collections import Counter, defaultdict
from pathlib import Path
import math
import struct
import sys
import tempfile

sys.dont_write_bytecode = True
from maillages import exporter

UNIT = 1_000_000


def moins(a, b):
    return tuple(x-y for x, y in zip(a, b))


def produit(a, b):
    return sum(x*y for x, y in zip(a, b))


def croise(a,b):
    return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])


def bornes(points):
    ps=list(points)
    return tuple(min(p[i] for p in ps) for i in range(3)),tuple(max(p[i] for p in ps) for i in range(3))


def chevauche(x,y):
    return all(x[0][i]<=y[1][i] and y[0][i]<=x[1][i] for i in range(3))


def separes(a,b):
    def aretes(x):
        return [moins(x[(i+1)%3],x[i]) for i in range(3)]
    u,v=aretes(a),aretes(b)
    na,nb=croise(u[0],u[1]),croise(v[0],v[1])
    axes=[na,nb]+[croise(i,j) for i in u for j in v]
    if croise(na,nb)==(0,0,0):
        axes.extend(croise(na,e) for e in u+v)
    for n in axes:
        if n==(0,0,0): continue
        x,y=[produit(n,p) for p in a],[produit(n,p) for p in b]
        if max(x)<min(y) or max(y)<min(x):return True
    return False


def verifier(faces):
    born=[bornes(f) for f in faces]
    ordres=sorted(range(len(faces)),key=lambda i:born[i][0][0])
    actifs=[]
    voisins=0
    for i in ordres:
        actifs=[j for j in actifs if born[j][1][0]>=born[i][0][0]]
        for j in actifs:
            if not chevauche(born[i],born[j]):continue
            u,v=faces[i],faces[j]
            if set(u)&set(v):
                # Les voisins se touchent à la frontière. Test entier
                # après retrait de 3 ppm autour de leurs sommets/arêtes ;
                # aucune intersection intérieure à cette résolution.
                def contracter(t):
                    s=[sum(p[k] for p in t) for k in range(3)]
                    return [tuple(999997*p[k]+s[k] for k in range(3)) for p in t]
                u,v=contracter(u),contracter(v)
                voisins+=1
            if not separes(u,v):
                raise ValueError(f"auto-intersection {i} {j} {faces[i]} {faces[j]}")
        actifs.append(i)
    return voisins


def modele():
    source=Path(__file__).resolve().parents[1]/"heritage/ressources/Maillages/SM_RicocheyBumper.glb"
    with tempfile.TemporaryDirectory() as d:
        dest=Path(d)/"bumper.sommets"
        exporter(source,dest)
        points=[tuple(round(x*UNIT) for x in p[:3]) for p in struct.iter_unpack("<8f",dest.read_bytes())]
    faces=list(zip(points[::3],points[1::3],points[2::3]))
    assert len(faces)==4700 and len(set(points))==2310
    assert len({tuple(sorted(f)) for f in faces})==4700
    edges=defaultdict(list)
    for i,(a,b,c) in enumerate(faces):
        assert croise(moins(b,a),moins(c,a))!=(0,0,0)
        for u,v in [(a,b),(b,c),(c,a)]:
            edges[tuple(sorted((u,v)))].append(i)
    assert Counter(map(len,edges.values()))=={2:6970,4:40}
    liens=defaultdict(set)
    for ids in edges.values():
        if len(ids)==2:
            a,b=ids
            liens[a].add(b)
            liens[b].add(a)
    groupes=[]; vus=set()
    for i in range(len(faces)):
        if i in vus:continue
        queue=[i];v=set()
        while queue:
            u=queue.pop()
            if u in v:continue
            v.add(u);queue.extend(liens[u]-v)
        vus|=v
        groupes.append([faces[j] for j in sorted(v)])
    groupes.sort(key=len)
    assert list(map(len,groupes))==[188,2208,2304]
    for g in groupes:
        liens=defaultdict(lambda:defaultdict(set))
        edges=Counter()
        for a,b,c in g:
            for i,j,k in [(a,b,c),(b,c,a),(c,a,b)]:
                liens[i][j].add(k);liens[i][k].add(j)
                edges[i,j]+=1
        assert all(n==1 and edges[b,a]==1 for (a,b),n in edges.items())
        assert sum(produit(a,croise(b,c)) for a,b,c in g)<0
        for link in liens.values():
            assert all(len(val)==2 for val in link.values())
            seen=set();front=[next(iter(link))]
            while front:
                u=front.pop()
                if u not in seen:
                    seen.add(u);front.extend(link[u]-seen)
            assert len(seen)==len(link)
        n=verifier(g)
        print(f"Coquille {len(g)} facettes fermée ; SAT exact hors voisins, {n} voisins contrôlés à 3 ppm.")
    return groupes


def entete(groupes):
    tris=[];nodes=[]
    vertices=sorted({p for g in groupes for f in g for p in f});index={p:i for i,p in enumerate(vertices)}
    def bvh(faces):
        mini,maxi=bornes(p for f in faces for p in f)
        node=len(nodes)
        nodes.append(None)
        if len(faces)<=8:
            premier=len(tris)
            tris.extend(tuple(index[p] for p in f) for f in faces)
            nodes[node]=(*mini,*maxi,premier,len(faces),0)
        else:
            axe=max(range(3),key=lambda x:maxi[x]-mini[x])
            fs=sorted(faces,key=lambda f:sum(p[axe] for p in f))
            mid=len(fs)//2
            g,d=bvh(fs[:mid]),bvh(fs[mid:])
            nodes[node]=(*mini,*maxi,g,0,d)
        return node
    racines=[bvh(g) for g in groupes]
    def ecrire(o,w=4):
        ts=["{"+",".join(map(str,v))+"}" for v in o]
        return "".join("    "+",".join(ts[i:i+w])+",\n" for i in range(0,len(ts),w))
    return ("// Généré par moteur/bumper_occlusion.py depuis SM_RicocheyBumper.glb.\n"
            "inline constexpr int Sommets[][3]{\n"+ecrire(vertices)+"};\n"
            "inline constexpr unsigned short Triangles[][3]{\n"+ecrire(tris,6)+"};\n"
            "inline constexpr Noeud Arbre[]{\n"+ecrire(nodes,2)+"};\n"
            "inline constexpr unsigned short Racines[]{"+",".join(map(str,racines))+"};\n")

if __name__=="__main__":
    if len(sys.argv)!=2:raise SystemExit("usage: bumper_occlusion.py chemin-vers-entête")
    Path(sys.argv[1]).write_text(entete(modele()),encoding="utf-8")
