"""Contrôle continu entre les bras (mains comprises) et le jean de l'acteur.

Les déformations des trois sommets d'un triangle sont affines en chacun
des poids. Un plan séparant tous les coins de la boîte des poids sépare
donc les deux triangles pendant tout le mouvement, même entre deux images.
Le test est conservateur : une absence de certificat fait échouer le contrôle.
"""
import argparse
import json
from pathlib import Path

import bpy
import numpy as np
from scipy.spatial import cKDTree

from acteur import axes, sommets
from appuis import corriger
from importer import MODELE, PLANS, verifier


def membres(modele, q, tags):
    verifier(modele, MODELE)
    bpy.ops.wm.open_mainfile(filepath=str(modele.resolve()), load_ui=False, use_scripts=False)
    humain = bpy.data.objects["Human"]
    next(m for m in humain.modifiers if m.type == "SUBSURF").levels = 1
    bpy.context.view_layer.update()
    objet = humain.evaluated_get(bpy.context.evaluated_depsgraph_get())
    peau = np.flatnonzero(tags == 1)
    dist, indice = cKDTree(axes(sommets(humain))).query(q[peau])
    assert dist.max() < .00005
    os = ("upperarm", "lowerarm", "wrist", "metacarpal", "finger")
    for cote in (".L", ".R"):
        ids = {g.index for g in objet.vertex_groups if g.name.startswith(os) and g.name.endswith(cote)}
        assert len(ids) >= 24
        # Inclure même le bord des manches, sans couper au poignet ni à la paume.
        bras = np.array([any(g.group in ids and g.weight > .001 for g in v.groups)
                         for v in objet.data.vertices])
        tri = np.unique(peau[bras[indice]] // 3)
        assert len(tri) > 1000
        yield cote, tri


def intervalle(sommets):
    mini, maxi = sommets.min(axis=(1, 2)), sommets.max(axis=(1, 2))
    return (mini + maxi) * .5, (maxi - mini) * .5


def certificat(a, b, marge):
    # Un couple omis par le filtre des sphères est séparé d'au moins marge.
    centre, rayon = intervalle(a)
    milieu, ext = intervalle(b[:, None])
    distance = np.linalg.norm(rayon, axis=1) + np.linalg.norm(ext, axis=1).max() + marge
    candidats = cKDTree(milieu).query_ball_point(centre, distance)
    i = np.repeat(np.arange(len(a)), list(map(len, candidats)))
    j = np.concatenate(candidats).astype(int)
    ecart = np.abs(centre[i] - milieu[j]) - rayon[i] - ext[j]
    reste = ecart.max(axis=1) < marge
    i, j = i[reste], j[reste]
    if len(i) == 0:
        return 0, []
    echec = []
    for debut in range(0, len(i), 8192):
        ia, ib = i[debut:debut+8192], j[debut:debut+8192]
        x, y = a[ia], b[ib]
        # Les normales et les produits vectoriels des arêtes donnent des
        # directions candidates. Chaque projection teste l'enveloppe entière.
        premier = x.mean(axis=1)
        ar = np.roll(premier, 1, axis=1) - premier
        br = np.roll(y, 1, axis=1) - y
        directions = [
            np.cross(ar[:, 0], ar[:, 1]), np.cross(br[:, 0], br[:, 1]),
            premier.mean(axis=1) - y.mean(axis=1),
            *(np.cross(ar[:, u], br[:, v]) for u in range(3) for v in range(3)),
        ]
        n = np.stack(directions, axis=2)
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
        px = x.reshape(len(x), -1, 3) @ n
        py = y @ n
        ecarts = np.maximum(px.min(axis=1) - py.max(axis=1), py.min(axis=1) - px.max(axis=1))
        mauvais = ecarts.max(axis=1) < marge
        if mauvais.any():
            echec.extend(zip(ia[mauvais].tolist(), ib[mauvais].tolist()))
    return len(i), echec


def verifier_poses(modele, marge):
    q = np.fromfile(PLANS / "Proche.sommets", "<f4").reshape(-1, 8)[:, :3].astype(float)
    tags = np.fromfile(PLANS / "Proche.classes", "u1").repeat(3)
    code = np.fromfile(PLANS / "Proche.pose", "i1").reshape(len(q), 16)
    jean = tags == 3
    assert not code[jean].any()
    pantalons = {tapis: corriger(q, tags, tapis)[jean].reshape(-1, 3, 3) for tapis in (False, True)}
    rapport = {"marge_mm": marge * 1000., "jean_triangles": len(pantalons[False]), "bras": []}
    for cote, tri in membres(modele, q, tags):
        p = q.reshape(-1, 3, 3)[tri]
        c = code.reshape(-1, 3, 16)[tri]
        souffle = c[..., :3] * .0002
        panique = c[..., 4:7] * .0005
        matin = c[..., 8:14].copy().view("<i2") * .000025
        assert not c[..., [3, 7, 14, 15]].any()
        for jour in (False, True):
            # Bornes volontairement plus larges que geste() de film.rs.
            coins = np.stack([p + matin * jour + x * souffle + y * panique
                              for x in (-.05, 1.) for y in ((0.,) if jour else (0., 1.))], axis=1)
            assert coins[:, :, :, 1].max() < -.15
            for tapis, pantalon in pantalons.items():
                n, echec = certificat(coins, pantalon, marge)
                mesure = dict(cote=cote, matin=jour, tapis=tapis, triangles=len(tri),
                              couples=len(tri)*len(pantalon), projections=n, non_separes=len(echec))
                print(mesure, flush=True)
                rapport["bras"].append(mesure)
                if echec:
                    i, j = echec[0]
                    print("Premier couple à revoir :", tri[i], j, p[i].mean(0), pantalon[j].mean(0))
    return rapport


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("modele", type=Path)
    cli.add_argument("--rapport", type=Path)
    cli.add_argument("--mm", type=float, default=2.)
    args = cli.parse_args()
    if not 0.01 <= args.mm <= 50:
        cli.error("Marge attendue en millimètres, entre 0,01 et 50.")
    rapport = verifier_poses(args.modele, args.mm / 1000.)
    if args.rapport:
        args.rapport.write_text(json.dumps(rapport, ensure_ascii=False, indent=2) + "\n")
    if any(t["non_separes"] for t in rapport["bras"]):
        raise SystemExit("Séparation non démontrée")
