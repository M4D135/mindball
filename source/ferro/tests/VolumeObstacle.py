"""Vérifie les sommets des vrais GLB, via le même export que le rendu Metal."""
import math
from collections import Counter
from pathlib import Path
import struct
import sys
import tempfile

ferro = Path(__file__).resolve().parents[1]
sys.dont_write_bytecode = True

sys.path.insert(0, str(ferro / "moteur"))
from maillages import exporter

with tempfile.TemporaryDirectory() as dossier:
    for nom in ("Pyramid", "Cone", "Cylinder"):
        dest = Path(dossier) / "forme.sommets"
        exporter(ferro / "heritage/ressources/Maillages" / f"SM_Ricochey{nom}.glb", dest)
        points = {tuple(round(x, 6) for x in v[:3])
                  for v in struct.iter_unpack("<8f", dest.read_bytes())}
        disque = {tuple(round(x, 6) for x in (.5*math.cos(2*math.pi*i/48),
                                                  .5*math.sin(2*math.pi*i/48), z))
                  for i in range(48) for z in ([.5] if nom == "Cone" else [-.5, .5])}
        base = {(.5*x, .5*y, .5) for x in [-1, 1] for y in [-1, 1]}
        attendu = base | {(0., 0., -.5)} if nom == "Pyramid" else (
                  disque | {(0., 0., -.5)} if nom == "Cone" else disque)
        assert len(attendu) == len(points) and all(
            min(max(abs(x-y) for x, y in zip(v, q)) for q in points) <= 2e-6 for v in attendu), nom
print("Pyramide, cône et cylindre : sommets des volumes analytiques conformes au maillage Metal.")

# Chaque triangle réel de la sphère doit appartenir à l'un des carreaux
# coplanaires utilisés par le filtre (avec un triangle à chaque pôle).
with tempfile.TemporaryDirectory() as dossier:
    dest = Path(dossier) / "sphere.sommets"
    exporter(ferro / "heritage/ressources/Maillages/SM_RicocheyBall.glb", dest)
    sommets = list(struct.iter_unpack("<8f", dest.read_bytes()))
    assert len(sommets) == 9024 * 3

    def position(v):
        x, y, z = v[:3]
        k = round((math.asin(max(-1., min(1., 2*y))) / math.pi + .5)*48)
        j = round(math.atan2(z, x)*96/(2*math.pi)) % 96
        a, b = math.pi*(k/48-.5), 2*math.pi*j/96
        cible = (.5*math.cos(a)*math.cos(b), .5*math.sin(a), .5*math.cos(a)*math.sin(b))
        assert max(abs(p-q) for p,q in zip(cible,v)) <= 2e-6
        return k, j

    bandes = Counter()
    for triangle in zip(sommets[0::3], sommets[1::3], sommets[2::3]):
        tile = [position(v) for v in triangle]
        ks = sorted({k for k,_ in tile})
        assert len(ks) == 2 and ks[1] == ks[0]+1
        js = sorted({j for k,j in tile if k not in (0,48)})
        assert len(js) == 2 and (js[1] == js[0]+1 or js == [0,95])
        bandes[(ks[0],95 if js==[0,95] else js[0])] += 1
    assert len(bandes) == 48*96 and all(n == (1 if k in (0,47) else 2) for (k,_),n in bandes.items())
for k in range(48):
    a,b = math.pi*(k/48-.5), math.pi*((k+1)/48-.5)
    y0,y1 = .5*math.sin(a), .5*math.sin(b)
    r0,r1 = .5*math.cos(a)*math.cos(math.pi/96), .5*math.cos(b)*math.cos(math.pi/96)
    p = (r1-r0)/(y1-y0)
    assert (r0-p*y0)/math.hypot(1., p) > .4994  # rapide exclusion du mince bord
print("Sphère : 9 024 triangles, 48 bandes par 96 secteurs, plans conformes à l'export Metal.")
