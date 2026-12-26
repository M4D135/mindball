#!/usr/bin/env python3
"""Exporte le volume fermé de l'actuel maillage biseauté Brick pour le CPU."""
from collections import Counter
import math
from pathlib import Path
import struct
import sys
import tempfile

sys.dont_write_bytecode = True
from maillages import exporter

PAS = 1_000_000


def modele():
    source = (Path(__file__).resolve().parents[1] /
              "heritage/ressources/Maillages/SM_RicocheyBrick.glb")
    with tempfile.TemporaryDirectory() as dossier:
        dest = Path(dossier) / "brick.sommets"
        exporter(source, dest)
        points = [tuple(round(x*PAS) for x in v[:3])
                  for v in struct.iter_unpack("<8f", dest.read_bytes())]
    vertices = sorted(set(points))
    index = {x:i for i,x in enumerate(vertices)}
    faces, edges = [], Counter()
    for a,b,c in zip(points[0::3],points[1::3],points[2::3]):
        e,f = tuple(y-x for x,y in zip(a,b)), tuple(y-x for x,y in zip(a,c))
        n = (e[1]*f[2]-e[2]*f[1],e[2]*f[0]-e[0]*f[2],e[0]*f[1]-e[1]*f[0])
        if math.hypot(*n) < 1:
            continue
        i,j,k = index[a],index[b],index[c]
        faces.append((i,j,k))
        for u,w in ((i,j),(j,k),(k,i)):
            edges[tuple(sorted((u,w)))]+=1
    # Le test d'intérieur ne doit pas interpréter un objet ouvert ni
    # une fausse jonction de deux coquilles au seul sommet commun.
    liens = [dict() for _ in vertices]
    for v in faces:
        for i in range(3):
            a,b,c = v[i],v[(i+1)%3],v[(i+2)%3]
            liens[a].setdefault(b,set()).add(c)
            liens[a].setdefault(c,set()).add(b)
    for voisins in liens:
        assert voisins and all(len(seconde)==2 for seconde in voisins.values())
        vus, front = set(), [next(iter(voisins))]
        while front:
            u = front.pop()
            if u not in vus:
                vus.add(u)
                front.extend(voisins[u]-vus)
        assert len(vus)==len(voisins)
    assert all(min(p[i] for p in vertices)==-PAS//2 and max(p[i] for p in vertices)==PAS//2
               for i in range(3))
    assert len(vertices)==380 and len(faces)==756 and len(edges)==1134
    assert all(n==2 for n in edges.values())  # fermeture après soudure à la microunité
    return vertices, faces


def entete():
    vertices, faces = modele()
    def motifs(table, largeur):
        items = ["{"+",".join(map(str,v))+"}" for v in table]
        return "".join("    "+",".join(items[i:i+largeur])+",\n"
                       for i in range(0,len(items),largeur))
    return ("// Généré par moteur/brique_occlusion.py depuis SM_RicocheyBrick.glb.\n"
            "inline constexpr int SommetsBruts[][3]{\n"+motifs(vertices,4)+"};\n"
            "inline constexpr unsigned short Faces[][3]{\n"+motifs(faces,7)+"};\n")


if __name__ == "__main__":
    if len(sys.argv)!=2:
        raise SystemExit("usage: brique_occlusion.py chemin-vers-VolumeBriqueDonnees.inl")
    Path(sys.argv[1]).write_text(entete(),encoding="utf-8")
