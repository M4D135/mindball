"""Vérifier sur les triangles du film les appuis des pieds et du jean."""
import json
import numpy as np
from importer import PLANS

LIEUX = ("Chambre", "Foret", "Plage", "Cercle", "Bains")


def _smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def corriger(q, tags, chambre):
    """Même correction que Plateau.metal, y dirigé vers le bas."""
    r = np.array(q, dtype=float, copy=True)
    sol = 0.0104 if chambre else 0.0
    pied = ((tags == 1) | (tags == 3)) & (r[:, 2] < -0.45) & (r[:, 1] > -0.15)
    if np.any(pied):
        talon = np.where(r[pied, 0] < 0.0, 0.716, 0.616)
        appui = 0.0144 * (1.0 - _smooth(0.005, 0.117, -r[pied, 2] - talon))
        cheville = 1.0 - _smooth(0.05, 0.15, -r[pied, 1])
        r[pied, 1] = np.minimum(r[pied, 1] - (sol + appui) * cheville, -sol - 0.0002)
    siege = (tags == 3) & (r[:, 2] >= -0.45) & (r[:, 1] > -0.05)
    if np.any(siege):
        r[siege, 1] -= (sol - 0.00505) * (1.0 - _smooth(0.012, 0.05, -r[siege, 1]))
    return r


def _charger(nom):
    d = np.fromfile(PLANS / f"{nom}.sommets", "<f4").reshape(-1, 8)
    c = np.fromfile(PLANS / f"{nom}.classes", "u1")
    if not len(c) or len(c)*3 != len(d) or not np.isfinite(d).all():
        raise ValueError(f"Géométrie invalide : {nom}")
    return d[:, :3].astype(float), c


def _appuis(tri, ct, bas):
    sel = {}
    for nom, m in [
        ("pied_gauche", (ct == 1) & (tri[:, :, 2] < -0.45).all(axis=1) & (tri[:, :, 0] < 0).any(axis=1)),
        ("pied_droit", (ct == 1) & (tri[:, :, 2] < -0.45).all(axis=1) & (tri[:, :, 0] > 0).any(axis=1)),
        ("siege", (ct == 3) & (tri[:, :, 2] >= -0.45).all(axis=1)),
    ]:
        sel[nom] = np.flatnonzero(m & bas)
    if not np.array_equal(np.sort(np.concatenate(list(sel.values()))), np.flatnonzero((ct > 0) & bas)):
        raise ValueError("Autre point du corps à moins de 25 mm du sol")
    return sel


def _support(lieu, accessoires):
    q, c = _charger("Fond" if lieu == "Chambre" else lieu)
    tri = q.reshape(-1, 3, 3)[c != 71]
    if lieu == "Chambre":
        tri = np.concatenate((accessoires, tri))
    # Exclure les éléments entièrement au-dessus de la zone des appuis,
    # comme le dais de la tente, et ceux très en dessous du plancher.
    return tri[(tri[:, :, 1].max(1) >= -.05) & (tri[:, :, 1].min(1) <= .05)]


def _separation(corps, support):
    """Borne inférieure sur tout couple de triangles dont les boîtes se recouvrent."""
    if not len(support):
        return None, 0
    xmin, xmax = corps[:, :, 0].min(axis=1, keepdims=True), corps[:, :, 0].max(axis=1, keepdims=True)
    zmin, zmax = corps[:, :, 2].min(axis=1, keepdims=True), corps[:, :, 2].max(axis=1, keepdims=True)
    sxmin, sxmax = support[:, :, 0].min(axis=1), support[:, :, 0].max(axis=1)
    szmin, szmax = support[:, :, 2].min(axis=1), support[:, :, 2].max(axis=1)
    cand = np.flatnonzero((sxmin <= xmax.max()) & (sxmax >= xmin.min()) & (szmin <= zmax.max()) & (szmax >= zmin.min()))
    meilleur, couples = np.inf, 0
    for debut in range(0, len(corps), 256):
        s = slice(debut, debut+256)
        i, j = np.nonzero((sxmin[cand] <= xmax[s]) & (sxmax[cand] >= xmin[s]) &
                          (szmin[cand] <= zmax[s]) & (szmax[cand] >= zmin[s]))
        if len(j):
            couples += len(j)
            ecart = support[cand[j], :, 1].min(1) - corps[debut+i, :, 1].max(1)
            meilleur = min(meilleur, float(ecart.min()))
    return meilleur, couples


def _contact(corps, support):
    """Borne supérieure : verticale du sommet le plus bas au premier sol traversé."""
    if not len(support):
        return None, 0
    xmin, xmax = corps[:, :, 0].min(), corps[:, :, 0].max()
    zmin, zmax = corps[:, :, 2].min(), corps[:, :, 2].max()
    cand = support[(support[:, :, 0].min(axis=1) <= xmax) & (support[:, :, 0].max(axis=1) >= xmin)
                   & (support[:, :, 2].min(axis=1) <= zmax) & (support[:, :, 2].max(axis=1) >= zmin)]
    if not len(cand):
        return None, 0
    sommet = corps[np.unravel_index(np.argmax(corps[:, :, 1]), corps.shape[:2])]
    p = cand.reshape(-1, 3, 3)
    v0, v1, v2 = p[:, 0], p[:, 1], p[:, 2]
    den = (v1[:, 2] - v2[:, 2]) * (v0[:, 0] - v2[:, 0]) + (v2[:, 0] - v1[:, 0]) * (v0[:, 2] - v2[:, 2])
    ok = np.abs(den) > 1e-14
    if not np.any(ok):
        return None, 0
    p, v0, v1, v2, den = p[ok], v0[ok], v1[ok], v2[ok], den[ok]
    a = ((v1[:, 2] - v2[:, 2]) * (sommet[0] - v2[:, 0]) + (v2[:, 0] - v1[:, 0]) * (sommet[2] - v2[:, 2])) / den
    b = ((v2[:, 2] - v0[:, 2]) * (sommet[0] - v2[:, 0]) + (v0[:, 0] - v2[:, 0]) * (sommet[2] - v2[:, 2])) / den
    c = 1.0 - a - b
    m = (a >= -1e-9) & (b >= -1e-9) & (c >= -1e-9)
    if not np.any(m):
        return None, 0
    haut = np.min(a[m] * v0[m, 1] + b[m] * v1[m, 1] + c[m] * v2[m, 1])
    return float(haut - sommet[1]), int(np.count_nonzero(m))


def verifier_appuis():
    q0, ct = _charger("Proche")
    tags = np.repeat(ct, 3).astype(int)
    pose = np.fromfile(PLANS / "Proche.pose", "i1").reshape(len(q0), 16)
    bilan = {"lieux": {}}
    tri0 = q0.reshape(-1, 3, 3)
    for lieu in LIEUX:
        qc = corriger(q0, tags, lieu == "Chambre")
        tri = qc.reshape(-1, 3, 3)
        bas = np.maximum(tri0[:, :, 1], tri[:, :, 1]).max(1) > -.025
        sel = _appuis(tri, ct, bas)
        mobiles = (qc != q0).any(1) | ((ct > 0) & bas).repeat(3)
        if pose[mobiles].any():
            raise ValueError(f"{lieu}: pose non nulle sur appui")
        pers0 = tri0[np.isin(ct, [1, 2, 3, 4, 5, 6])]
        pers = tri[np.isin(ct, [1, 2, 3, 4, 5, 6])]
        n0 = np.cross(pers0[:, 1] - pers0[:, 0], pers0[:, 2] - pers0[:, 0])
        n1 = np.cross(pers[:, 1] - pers[:, 0], pers[:, 2] - pers[:, 0])
        if np.any(np.linalg.norm(n0, axis=1) <= 0) or np.any(np.linalg.norm(n1, axis=1) <= 0) or np.any(np.einsum("ij,ij->i", n0, n1) <= 0):
            raise ValueError(f"{lieu}: triangle personnage inversé ou écrasé")
        support = _support(lieu, tri0[ct == 0])
        entree = {"appuis": {}, "triangles_personnage": len(pers),
                  "sommets_immobiles_verifies": int(mobiles.sum())}
        for k, idx in sel.items():
            if not len(idx):
                raise ValueError(f"{lieu}/{k}: aucun triangle d'appui")
            sep, couples = _separation(tri[idx], support)
            gap, nb = _contact(tri[idx], support)
            if not couples or sep is None or not np.isfinite(sep) or sep <= 0:
                raise ValueError(f"{lieu}/{k}: séparation non positive {sep}")
            if gap is None or not sep - 1.e-9 <= gap < 0.003:
                raise ValueError(f"{lieu}/{k}: contact non prouvé {gap}")
            entree["appuis"][k] = {"triangles": int(len(idx)), "separation_min_mm": sep * 1000.0,
                                   "couples_recouvrement": int(couples), "contact_majorant_mm": gap * 1000.0,
                                   "rayons_contenus": int(nb)}
        bilan["lieux"][lieu] = entree
    return bilan


if __name__ == "__main__":
    print(json.dumps(verifier_appuis(), ensure_ascii=False, indent=2))
