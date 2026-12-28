"""Salle de bains années 70 de MINDBALL. Modèles et matières originaux, CC0 1.0.

Toutes les coordonnées sont en mètres, Z vertical, sommets directement en
coordonnées monde. Le sol fini affleure à z = 0 ; mur arrière à y = 2.92,
mur gauche à x = -2.66.
"""
from math import atan2, cos, exp, hypot, pi, sin, tau
from random import Random

from mathutils import Euler, Vector

from atelier import boite, mat, objet, ovale, ruban, source, tours, trait, tube


class _Lot:
    """Assemble des géométries partageant un même matériau en un seul maillage."""

    def __init__(self, m):
        self.m = m
        self.p = []
        self.f = []
        self.sommets = {}

    def _add(self, pts, faces):
        if not pts:
            return
        base = len(self.p)
        self.p.extend(pts)
        self.f.extend(tuple(i + base for i in fc) for fc in faces)

    def quad(self, a, b, c, d):
        # Les plis d’une même étoffe doivent être continus, y compris pour
        # les normales et pour le dépliage UV après la réunion des objets.
        face = []
        for q in (a, b, c, d):
            if q not in self.sommets:
                self.sommets[q] = len(self.p)
                self.p.append(q)
            face.append(self.sommets[q])
        self.f.append(tuple(face))

    def box(self, c, s, rot=None):
        dx, dy, dz = s[0] * 0.5, s[1] * 0.5, s[2] * 0.5
        pts = [
            (-dx, -dy, -dz), (dx, -dy, -dz), (dx, dy, -dz), (-dx, dy, -dz),
            (-dx, -dy, dz), (dx, -dy, dz), (dx, dy, dz), (-dx, dy, dz),
        ]
        if rot is not None:
            m = Euler(rot).to_matrix()
            orig = Vector(c)
            pts = [tuple(orig + m @ Vector(q)) for q in pts]
        else:
            cx, cy, cz = c
            pts = [(cx + q[0], cy + q[1], cz + q[2]) for q in pts]
        faces = (
            (0, 3, 2, 1), (4, 5, 6, 7),
            (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7),
        )
        self._add(pts, faces)

    def tile_z(self, cx, cy, z_bot, z_top, sx, sy, bev=0.0025):
        hx, hy = sx * 0.5, sy * 0.5
        b = min(bev, hx * 0.35, hy * 0.35, (z_top - z_bot) * 0.45)
        zm = z_top - b
        x0, x1, y0, y1 = cx - hx, cx + hx, cy - hy, cy + hy
        pts = (
            (x0, y0, z_bot), (x1, y0, z_bot), (x1, y1, z_bot), (x0, y1, z_bot),
            (x0, y0, zm), (x1, y0, zm), (x1, y1, zm), (x0, y1, zm),
            (x0 + b, y0 + b, z_top), (x1 - b, y0 + b, z_top),
            (x1 - b, y1 - b, z_top), (x0 + b, y1 - b, z_top),
        )
        faces = (
            (0, 3, 2, 1), (8, 9, 10, 11),
            (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7),
            (4, 5, 9, 8), (5, 6, 10, 9), (6, 7, 11, 10), (7, 4, 8, 11),
        )
        self._add(pts, faces)

    def tile_back(self, cx, cz, y_front, y_back, sx, sz, bev=0.002):
        hx, hz = sx * 0.5, sz * 0.5
        b = min(bev, hx * 0.35, hz * 0.35, (y_back - y_front) * 0.45)
        ym = y_front + b
        x0, x1, z0, z1 = cx - hx, cx + hx, cz - hz, cz + hz
        pts = (
            (x0, y_back, z0), (x1, y_back, z0), (x1, y_back, z1), (x0, y_back, z1),
            (x0, ym, z0), (x1, ym, z0), (x1, ym, z1), (x0, ym, z1),
            (x0 + b, y_front, z0 + b), (x1 - b, y_front, z0 + b),
            (x1 - b, y_front, z1 - b), (x0 + b, y_front, z1 - b),
        )
        faces = (
            (0, 3, 2, 1), (8, 9, 10, 11),
            (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7),
            (4, 5, 9, 8), (5, 6, 10, 9), (6, 7, 11, 10), (7, 4, 8, 11),
        )
        self._add(pts, faces)

    def tile_left(self, cy, cz, x_front, x_back, sy, sz, bev=0.002):
        hy, hz = sy * 0.5, sz * 0.5
        b = min(bev, hy * 0.35, hz * 0.35, (x_front - x_back) * 0.45)
        xm = x_front - b
        y0, y1, z0, z1 = cy - hy, cy + hy, cz - hz, cz + hz
        pts = (
            (x_back, y0, z0), (x_back, y1, z0), (x_back, y1, z1), (x_back, y0, z1),
            (xm, y0, z0), (xm, y1, z0), (xm, y1, z1), (xm, y0, z1),
            (x_front, y0 + b, z0 + b), (x_front, y1 - b, z0 + b),
            (x_front, y1 - b, z1 - b), (x_front, y0 + b, z1 - b),
        )
        faces = (
            (0, 3, 2, 1), (8, 9, 10, 11),
            (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7),
            (4, 5, 9, 8), (5, 6, 10, 9), (6, 7, 11, 10), (7, 4, 8, 11),
        )
        self._add(pts, faces)

    def loft(self, rings):
        avant = None
        for sec in rings:
            debut = len(self.p)
            self.p.extend(sec)
            courant = range(debut, len(self.p))
            if avant is not None and (len(avant) > 1 or len(courant) > 1):
                self.f.extend(ruban(avant, courant))
            avant = courant

    def tube_path(self, points, rayon, n=8, ferme=False):
        p = []
        for q in points:
            vq = Vector(q)
            if not p or (vq - p[-1]).length > 1e-6:
                p.append(vq)
        if ferme and len(p) > 1 and (p[0] - p[-1]).length < 1e-6:
            p.pop()
        if len(p) < (3 if ferme else 2):
            return
        debut = len(self.p)
        axe = None
        for i, q in enumerate(p):
            a = p[i - 1] if i or ferme else q
            b = p[(i + 1) % len(p)] if i + 1 < len(p) or ferme else q
            t = (q - a).normalized() + (b - q).normalized()
            t = t.normalized() if t.length > 1e-6 else (b - a).normalized()
            if axe is not None:
                axe = axe - t * t.dot(axe)
            if axe is None or axe.length < 0.01:
                axe = t.orthogonal()
            axe.normalize()
            v = t.cross(axe)
            self.p.extend(
                tuple(q + rayon * (axe * cos(tau * k / n) + v * sin(tau * k / n)))
                for k in range(n)
            )
            if i:
                self.f.extend(ruban(
                    range(debut + (i - 1) * n, debut + i * n),
                    range(debut + i * n, debut + (i + 1) * n),
                ))
        if ferme:
            dernier = len(self.p) - n
            v0 = Vector(self.p[dernier])
            j = min(range(n), key=lambda k: (Vector(self.p[debut + k]) - v0).length)
            self.f.extend(ruban(
                range(dernier, len(self.p)),
                [debut + (j + k) % n for k in range(n)],
            ))
        else:
            fin = len(self.p)
            self.f.append(tuple(reversed(range(debut, debut + n))))
            self.f.append(tuple(range(fin - n, fin)))

    def build(self, nom, doux=False):
        if self.p:
            return objet(nom, self.p, self.f, self.m, doux)
        return None


def _grille(nom, grid, m, doux=True, inverser=False):
    nu, nv = len(grid), len(grid[0])
    pts = [grid[ui][vi] for ui in range(nu) for vi in range(nv)]
    faces = []
    for ui in range(nu - 1):
        for vi in range(nv - 1):
            a = ui * nv + vi
            b = (ui + 1) * nv + vi
            c = (ui + 1) * nv + (vi + 1)
            d = ui * nv + (vi + 1)
            faces.append((a, d, c, b) if inverser else (a, b, c, d))
    return objet(nom, pts, faces, m, doux)


def _materiaux():
    return {
        "fai1": mat("B_faience_1", "68b0a2", rug=0.22, bruit=2.4, grain=0.0005, autre="54988b"),
        "fai2": mat("B_faience_2", "78beb0", rug=0.20, bruit=2.6, grain=0.0005, autre="60a598"),
        "fai_h": mat("B_faience_haut", "8ec8ba", rug=0.22, bruit=2.5, grain=0.0005, autre="74b2a4"),
        "jade_f": mat("B_jade_fonce", "36766c", rug=0.24, bruit=2.2, autre="285d55"),
        "platre": mat("B_platre", "cde0d4", rug=0.82, bruit=6.0, grain=0.0018, autre="b4cabe"),
        "joint": mat("B_joint", "c4c8be", rug=0.88, bruit=18.0, grain=0.002, autre="a8aea4"),
        "sol_j": mat("B_sol_joint", "586662", rug=0.90, bruit=16.0, grain=0.002, autre="424e4a"),
        "sol_a": mat("B_sol_a", "cfd8cc", rug=0.34, bruit=4.0, grain=0.0008, autre="bac4b8"),
        "sol_b": mat("B_sol_b", "96b6aa", rug=0.36, bruit=4.2, grain=0.0008, autre="7ea094"),
        "creme": mat("B_creme", "ede4cc", rug=0.26, bruit=2.5, autre="d8ceb4"),
        "mandarine": mat("B_mandarine", "df6c24", rug=0.28, bruit=2.8, autre="be5214"),
        "turq": mat("B_turquoise", "46a49c", rug=0.26, bruit=2.5, autre="32847c"),
        "corail": mat("B_corail", "dc786a", rug=0.32, bruit=3.0, autre="bd5c50"),
        "porc": mat("B_porcelaine", "f3efe4", rug=0.14, bruit=1.2, autre="e6e0d2"),
        "porc_j": mat("B_porcelaine_jade", "cde4dc", rug=0.18, bruit=1.8, autre="b4d0c6"),
        "chrome": mat("B_chrome", "dde2e6", rug=0.10, metal=0.96, classe=65),
        "acier": mat("B_acier", "6e767a", rug=0.45, metal=0.75),
        "bois": mat("B_bois", "8c5c38", rug=0.52, bruit=7.0, grain=0.0018, autre="684024"),
        "bois_c": mat("B_bois_creme", "ebe2cc", rug=0.46, bruit=5.0, grain=0.001, autre="d4cab2"),
        "osier": mat("B_osier", "b68c54", rug=0.82, bruit=14.0, grain=0.003, autre="8f6838"),
        "osier_f": mat("B_osier_fonce", "8a6436", rug=0.85, bruit=12.0, grain=0.003, autre="684822"),
        "verre": mat(
            "B_verre", "d6ece8", rug=0.35, bruit=12.0, grain=0.0015,
            autre="b8dad6", lueur=0.35, jour=4.2, classe=68,
        ),
        "neon": mat("B_neon", "c8f0ff", rug=0.25, lueur=3.4, jour=0.45),
        "miroir": mat("B_miroir", "dce6e6", rug=0.02, metal=0.96, lueur=0.03, jour=0.08, classe=70),
        "rid": mat(
            "B_rideau", "e8ecd8", rug=0.86, bruit=8.0, grain=0.0012,
            autre="d4dac4", classe=66,
        ),
        "rid_o": mat(
            "B_rideau_mandarine", "dc6e28", rug=0.84, bruit=8.0, grain=0.0012,
            autre="bc5618", classe=66,
        ),
        "rid_j": mat(
            "B_rideau_jade", "3d8c7d", rug=0.84, bruit=8.0, grain=0.0012,
            autre="2c6e62", classe=66,
        ),
        "rid_t": mat(
            "B_rideau_turquoise", "68bab0", rug=0.84, bruit=8.0, grain=0.0012,
            autre="4e9c92", classe=66,
        ),
        "savon": mat("B_savon", "f2dfb0", rug=0.52, bruit=5.0, autre="dec894"),
        "towel": mat("B_serviette", "ece4d2", rug=0.96, bruit=38.0, grain=0.0035, autre="d4cab6"),
        "towel_j": mat("B_serviette_jade", "62a698", rug=0.96, bruit=38.0, grain=0.0035, autre="4c8c7e"),
        "towel_o": mat("B_serviette_mandarine", "d87434", rug=0.95, bruit=36.0, grain=0.0035, autre="b85c22"),
        "poil": mat("B_poil", "f4f2ec", rug=0.75),
    }


def _carrelage_sol(m):
    """Sol carrelé affleurant à z = 0 avec joints creusés de 5 mm, étendu pour le 21:9."""
    boite("B_sol_joints", (0.55, -0.35, -0.043), (6.80, 7.10, 0.080), m["sol_j"])
    lot_a = _Lot(m["sol_a"])
    lot_b = _Lot(m["sol_b"])
    lot_j = _Lot(m["jade_f"])
    pas = 0.250
    car = 0.245
    x0, y0 = -2.65, -3.75
    nx, ny = 26, 27
    for ix in range(nx):
        cx = x0 + (ix + 0.5) * pas
        for iy in range(ny):
            cy = y0 + (iy + 0.5) * pas
            bord = ix == 0 or iy == ny - 1
            if bord:
                lot_j.tile_z(cx, cy, -0.008, 0.0, car, car, 0.0022)
            elif (ix + iy) % 2 == 0:
                lot_a.tile_z(cx, cy, -0.008, 0.0, car, car, 0.0022)
            else:
                lot_b.tile_z(cx, cy, -0.008, 0.0, car, car, 0.0022)
    lot_a.build("B_sol_carreaux_creme")
    lot_b.build("B_sol_carreaux_jade")
    lot_j.build("B_sol_bordure_jade")


def _murs_et_faience(rng, m):
    """Murs arrière et gauche, découpe de fenêtre, faïences biseautées et frise années 70."""
    # Mur arrière : fond de joint (z <= 2.04) et plâtre peint au-dessus (sans chevauchement).
    boite("B_mur_arriere_joint", (0.55, 2.987, 0.98), (6.52, 0.146, 2.12), m["joint"])
    boite("B_mur_arriere_haut", (0.55, 2.984, 2.67), (6.52, 0.152, 1.26), m["platre"])

    # Mur gauche avec ouverture réelle pour la fenêtre : y in [0.65, 1.43], z in [0.81, 1.61].
    x_mid, x_ep = -2.737, 0.166
    boite("B_mur_gauche_bas", (x_mid, -0.37, 0.365), (x_ep, 6.86, 0.89), m["joint"])
    boite("B_mur_gauche_av", (x_mid, -1.575, 1.21), (x_ep, 4.45, 0.80), m["joint"])
    boite("B_mur_gauche_ar", (x_mid, 2.245, 1.21), (x_ep, 1.63, 0.80), m["joint"])
    boite("B_mur_gauche_md", (x_mid, -0.37, 1.825), (x_ep, 6.86, 0.43), m["joint"])
    boite("B_mur_gauche_haut", (-2.734, -0.37, 2.67), (0.172, 6.86, 1.26), m["platre"])

    # Baguette d'angle entre mur gauche (x=-2.650) et mur arrière (y=2.910).
    boite("B_angle_joint", (-2.651, 2.911, 1.02), (0.008, 0.008, 2.04), m["joint"])

    lot_f1 = _Lot(m["fai1"])
    lot_f2 = _Lot(m["fai2"])
    lot_fh = _Lot(m["fai_h"])
    lot_pl = _Lot(m["jade_f"])
    lot_cr = _Lot(m["creme"])
    lot_mo = _Lot(m["mandarine"])
    lot_mt = _Lot(m["turq"])
    lot_mj = _Lot(m["jade_f"])

    pas = 0.160
    car = 0.155

    def _ajouter_motif_arriere(cx, cz):
        # Rosace géométrique-florale années 70 en relief (sans coplanarité, y_front=2.905).
        yf = 2.906
        for dx, dz in ((-0.030, 0.0), (0.030, 0.0), (0.0, -0.028), (0.0, 0.028)):
            lot_mo.box((cx + dx, yf, cz + dz), (0.028, 0.005, 0.028), rot=(0.0, pi * 0.25, 0.0))
        lot_mt.box((cx, yf - 0.0015, cz), (0.022, 0.005, 0.022), rot=(0.0, pi * 0.25, 0.0))
        for sx in (-1.0, 1.0):
            for sz in (-1.0, 1.0):
                lot_mj.box(
                    (cx + sx * 0.052, yf + 0.0005, cz + sz * 0.036),
                    (0.016, 0.004, 0.016),
                    rot=(0.0, pi * 0.25, 0.0),
                )

    def _ajouter_motif_gauche(cy, cz):
        xf = -2.646
        for dy, dz in ((-0.030, 0.0), (0.030, 0.0), (0.0, -0.028), (0.0, 0.028)):
            lot_mo.box((xf, cy + dy, cz + dz), (0.005, 0.028, 0.028), rot=(pi * 0.25, 0.0, 0.0))
        lot_mt.box((xf + 0.0015, cy, cz), (0.005, 0.022, 0.022), rot=(pi * 0.25, 0.0, 0.0))
        for sy in (-1.0, 1.0):
            for sz in (-1.0, 1.0):
                lot_mj.box(
                    (xf - 0.0005, cy + sy * 0.052, cz + sz * 0.036),
                    (0.004, 0.016, 0.016),
                    rot=(pi * 0.25, 0.0, 0.0),
                )

    # Carrelage mur arrière : x de -2.646 à +3.754 (40 colonnes).
    x_start = -2.646
    for ix in range(40):
        cx = x_start + (ix + 0.5) * pas
        lot_pl.tile_back(cx, 0.048, 2.907, 2.915, car, 0.096, 0.002)
        for iz in range(6):
            cz = 0.100 + (iz + 0.5) * pas
            lot = lot_f1 if rng.random() < 0.62 else lot_f2
            lot.tile_back(cx, cz, 2.910, 2.915, car, car, 0.002)
        # Frise visible à z = 1.06..1.24 (listels crème + carreau crème + motif en relief).
        lot_cr.tile_back(cx, 1.070, 2.907, 2.915, car, 0.016, 0.002)
        lot_cr.tile_back(cx, 1.150, 2.909, 2.915, car, 0.135, 0.002)
        if not (-2.06 < cx < -1.34):
            _ajouter_motif_arriere(cx, 1.150)
        lot_cr.tile_back(cx, 1.230, 2.907, 2.915, car, 0.016, 0.002)
        for iz in range(5):
            cz = 1.240 + (iz + 0.5) * pas
            lot = lot_fh if rng.random() < 0.72 else lot_f2
            lot.tile_back(cx, cz, 2.910, 2.915, car, car, 0.002)
        lot_cr.tile_back(cx, 2.052, 2.906, 2.915, car, 0.022, 0.002)

    # Carrelage mur gauche : y de -3.652 à +2.908 (41 colonnes), découpé autour de la fenêtre.
    win_y0, win_y1 = 0.645, 1.435
    win_z0, win_z1 = 0.805, 1.615

    def _tuile_gauche_decoupee(lot, cy, cz, sy, sz, xf, xb):
        y0, y1 = cy - sy * 0.5, cy + sy * 0.5
        z0, z1 = cz - sz * 0.5, cz + sz * 0.5
        if y1 <= win_y0 or y0 >= win_y1 or z1 <= win_z0 or z0 >= win_z1:
            lot.tile_left(cy, cz, xf, xb, sy, sz, 0.002)
            return
        # Découper proprement la partie qui dépasse hors de l'ouverture de la fenêtre.
        if y0 < win_y0 < y1:
            ny_s = win_y0 - y0
            if ny_s > 0.012:
                lot.tile_left(y0 + ny_s * 0.5, cz, xf, xb, ny_s, sz, 0.0015)
        elif y0 < win_y1 < y1:
            ny_s = y1 - win_y1
            if ny_s > 0.012:
                lot.tile_left(win_y1 + ny_s * 0.5, cz, xf, xb, ny_s, sz, 0.0015)
        elif z0 < win_z0 < z1:
            nz_s = win_z0 - z0
            if nz_s > 0.012:
                lot.tile_left(cy, z0 + nz_s * 0.5, xf, xb, sy, nz_s, 0.0015)
        elif z0 < win_z1 < z1:
            nz_s = z1 - win_z1
            if nz_s > 0.012:
                lot.tile_left(cy, win_z1 + nz_s * 0.5, xf, xb, sy, nz_s, 0.0015)

    y_start = -3.652
    for iy in range(41):
        cy = y_start + (iy + 0.5) * pas
        lot_pl.tile_left(cy, 0.048, -2.647, -2.655, car, 0.096, 0.002)
        for iz in range(6):
            cz = 0.100 + (iz + 0.5) * pas
            lot = lot_f1 if rng.random() < 0.62 else lot_f2
            _tuile_gauche_decoupee(lot, cy, cz, car, car, -2.650, -2.655)
        dans_fen = (win_y0 - 0.08) < cy < (win_y1 + 0.08)
        _tuile_gauche_decoupee(lot_cr, cy, 1.070, car, 0.016, -2.647, -2.655)
        _tuile_gauche_decoupee(lot_cr, cy, 1.150, car, 0.135, -2.649, -2.655)
        if not dans_fen:
            _ajouter_motif_gauche(cy, 1.150)
        _tuile_gauche_decoupee(lot_cr, cy, 1.230, car, 0.016, -2.647, -2.655)
        for iz in range(5):
            cz = 1.240 + (iz + 0.5) * pas
            lot = lot_fh if rng.random() < 0.72 else lot_f2
            _tuile_gauche_decoupee(lot, cy, cz, car, car, -2.650, -2.655)
        lot_cr.tile_left(cy, 2.052, -2.646, -2.655, car, 0.022, 0.002)

    lot_f1.build("B_faience_turquoise")
    lot_f2.build("B_faience_jade")
    lot_fh.build("B_faience_clair")
    lot_pl.build("B_plinthes_jade")
    lot_cr.build("B_frise_fond_et_listels")
    lot_mo.build("B_frise_motif_mandarine")
    lot_mt.build("B_frise_motif_turquoise")
    lot_mj.build("B_frise_motif_jade")


def _fenetre_et_radiateur(m):
    """Petite fenêtre à 9 carreaux lumineux (y=1.04, z=1.21) + radiateur en fonte dessous."""
    yc, zc = 1.04, 1.21
    y0, y1 = 0.65, 1.43
    z0, z1 = 0.81, 1.61

    # Habillage de l'ébrasement (joues intérieures dans l'épaisseur du mur).
    boite("B_fenetre_joue_g", (-2.735, y0 + 0.012, zc), (0.17, 0.024, 0.80), m["bois_c"])
    boite("B_fenetre_joue_d", (-2.735, y1 - 0.012, zc), (0.17, 0.024, 0.80), m["bois_c"])
    boite("B_fenetre_linteau", (-2.735, yc, z1 - 0.012), (0.17, 0.752, 0.024), m["bois_c"])

    # Appui de fenêtre profond et chanfreiné, saillant dans la pièce.
    boite("B_fenetre_appui", (-2.688, yc, z0 - 0.008), (0.265, 0.90, 0.036), m["bois_c"], bord=0.006)
    boite("B_fenetre_bavette", (-2.638, yc, z0 - 0.036), (0.040, 0.86, 0.022), m["bois_c"], bord=0.004)

    # Chambranle (cadre mouluré extérieur sur le mur gauche).
    boite("B_fenetre_cadre_g", (-2.636, y0 - 0.018, zc + 0.015), (0.038, 0.058, 0.81), m["bois_c"], bord=0.005)
    boite("B_fenetre_cadre_d", (-2.636, y1 + 0.018, zc + 0.015), (0.038, 0.058, 0.81), m["bois_c"], bord=0.005)
    boite("B_fenetre_cadre_h", (-2.636, yc, z1 + 0.022), (0.038, 0.896, 0.058), m["bois_c"], bord=0.005)

    # Châssis ouvrant (montants, traverses et croisillons pour 3 x 3 = 9 carreaux).
    x_ch = -2.742
    boite("B_fenetre_ch_g", (x_ch, y0 + 0.042, zc), (0.046, 0.038, 0.752), m["bois_c"], bord=0.003)
    boite("B_fenetre_ch_d", (x_ch, y1 - 0.042, zc), (0.046, 0.038, 0.752), m["bois_c"], bord=0.003)
    boite("B_fenetre_ch_b", (x_ch, yc, z0 + 0.028), (0.046, 0.676, 0.038), m["bois_c"], bord=0.003)
    boite("B_fenetre_ch_h", (x_ch, yc, z1 - 0.042), (0.046, 0.676, 0.038), m["bois_c"], bord=0.003)

    iy0, iy1 = y0 + 0.061, y1 - 0.061
    iz0, iz1 = z0 + 0.047, z1 - 0.061
    dy_c = (iy1 - iy0) / 3.0
    dz_c = (iz1 - iz0) / 3.0

    for k in (1, 2):
        ym = iy0 + k * dy_c
        zm = iz0 + k * dz_c
        boite(f"B_fenetre_crois_v{k}", (x_ch, ym, (iz0 + iz1) * 0.5), (0.034, 0.022, iz1 - iz0 + 0.004), m["bois_c"], bord=0.002)
        boite(f"B_fenetre_crois_h{k}", (x_ch, yc, zm), (0.034, iy1 - iy0 + 0.004, 0.022), m["bois_c"], bord=0.002)

    # Neuf carreaux de verre dépoli lumineux (classe 68).
    lot_v = _Lot(m["verre"])
    for r in range(3):
        for c in range(3):
            py = iy0 + (c + 0.5) * dy_c
            pz = iz0 + (r + 0.5) * dz_c
            lot_v.box((-2.748, py, pz), (0.008, dy_c - 0.020, dz_c - 0.020))
    lot_v.build("B_fenetre_vitrage")

    # Crémone / poignée chromée sur le montant droit.
    boite("B_fenetre_embase", (-2.716, y1 - 0.042, zc), (0.010, 0.020, 0.068), m["chrome"], bord=0.002)
    trait(
        "B_fenetre_poignee",
        [(-2.712, y1 - 0.042, zc), (-2.684, y1 - 0.042, zc), (-2.684, y1 - 0.042, zc - 0.075)],
        0.006, m["chrome"], n=8,
    )

    # Petit radiateur rétro en fonte émaillée sous la fenêtre (z = 0.16..0.67).
    lot_rad = _Lot(m["porc"])
    n_el = 9
    for k in range(n_el):
        ry = 0.76 + k * 0.070
        for dx_col in (-0.022, 0.022):
            lot_rad.box((-2.565 + dx_col, ry, 0.415), (0.026, 0.042, 0.470))
        lot_rad.box((-2.565, ry, 0.655), (0.076, 0.046, 0.038))
        lot_rad.box((-2.565, ry, 0.175), (0.076, 0.046, 0.038))
    lot_rad.build("B_radiateur_corps")
    tube("B_radiateur_coll_h", (-2.565, 0.735, 0.652), (-2.565, 1.345, 0.652), 0.018, m["porc"], n=12)
    tube("B_radiateur_coll_b", (-2.565, 0.735, 0.178), (-2.565, 1.345, 0.178), 0.018, m["porc"], n=12)
    for by in (0.83, 1.25):
        for bz in (0.24, 0.59):
            tube(f"B_rad_patte_{by:.2f}_{bz:.2f}", (-2.652, by, bz), (-2.595, by, bz), 0.008, m["chrome"], n=8)
    # Robinet de radiateur et tuyaux d'arrivée ancrés dans le mur gauche.
    tube("B_rad_tuyau_h", (-2.652, 0.68, 0.652), (-2.565, 0.68, 0.652), 0.011, m["chrome"], n=10)
    tube("B_rad_tuyau_h2", (-2.565, 0.68, 0.652), (-2.565, 0.738, 0.652), 0.011, m["chrome"], n=10)
    tours(
        "B_rad_volant", (-2.565, 0.68, 0.685),
        [(0.0, 0.0), (0.008, 0.0), (0.008, 0.022), (0.026, 0.026), (0.026, 0.038), (0.0, 0.040)],
        m["creme"], n=14,
    )
    tube("B_rad_tuyau_b", (-2.652, 0.70, 0.178), (-2.565, 0.70, 0.178), 0.011, m["chrome"], n=10)
    tube("B_rad_tuyau_b2", (-2.565, 0.70, 0.178), (-2.565, 0.738, 0.178), 0.011, m["chrome"], n=10)


def _anneau_baignoire(cx, cy, a, b, z, n=56, pente_d=0.0):
    """Anneau superelliptique lisse pour la baignoire, avec dossier incliné à droite."""
    p = 3.2
    pts = []
    for i in range(n):
        th = tau * i / n
        c, s = cos(th), sin(th)
        d = (abs(c) ** p + abs(s) ** p) ** (1.0 / p)
        u, v = c / d, s / d
        xl = a * u
        if u > 0.0 and pente_d > 0.0:
            xl -= pente_d * (u ** 1.4)
        pts.append((cx + xl, cy + b * v, z))
    return pts


def _baignoire_et_douche(m):
    """Baignoire d'émail creuse à rebord continu sur pieds, robinet à gauche, douche chromée."""
    cx, cy = 1.09, 2.47

    # Coque émaillée creuse d'un seul tenant : fond externe -> paroi -> rebord roulé -> intérieur.
    profil = [
        (0.0, 0.0, 0.095, 0.0),
        (0.660, 0.250, 0.098, 0.0),
        (0.740, 0.310, 0.145, 0.0),
        (0.790, 0.345, 0.240, 0.0),
        (0.825, 0.365, 0.390, 0.0),
        (0.840, 0.372, 0.510, 0.0),
        (0.862, 0.386, 0.520, 0.0),
        (0.870, 0.390, 0.542, 0.0),
        (0.858, 0.380, 0.560, 0.0),
        (0.825, 0.352, 0.560, 0.0),
        (0.806, 0.336, 0.542, 0.0),
        (0.790, 0.326, 0.450, 0.032),
        (0.755, 0.305, 0.290, 0.072),
        (0.700, 0.270, 0.175, 0.095),
        (0.650, 0.235, 0.138, 0.095),
        (0.400, 0.130, 0.135, 0.060),
        (0.0, 0.0, 0.135, 0.0),
    ]
    lot_b = _Lot(m["porc"])
    rings = []
    for a, b, z, pente in profil:
        if a < 1e-6:
            rings.append([(cx - (0.04 if z > 0.12 else 0.0), cy, z)])
        else:
            rings.append(_anneau_baignoire(cx, cy, a, b, z, n=56, pente_d=pente))
    lot_b.loft(rings)
    lot_b.build("B_baignoire", doux=True)

    # Quatre pieds chromés galbés posés à z = 0 et épousant la coque sans la traverser.
    lot_pieds = _Lot(m["chrome"])
    for sx in (-1.0, 1.0):
        for sy in (-1.0, 1.0):
            px0, py0 = cx + sx * 0.55, cy + sy * 0.28
            # Patin galbé au sol (z = 0.000..0.036).
            patin = [
                (0.0, 0.000), (0.036, 0.000), (0.040, 0.014),
                (0.032, 0.028), (0.022, 0.038), (0.0, 0.038),
            ]
            p_rings = []
            for r, z in patin:
                if r < 1e-6:
                    p_rings.append([(px0, py0, z)])
                else:
                    p_rings.append([
                        (px0 + r * cos(tau * i / 14), py0 + r * sin(tau * i / 14), z)
                        for i in range(14)
                    ])
            lot_pieds.loft(p_rings)
            # Jambe galbée rejoignant la courbe externe de la cuve.
            lot_pieds.tube_path([
                (px0, py0, 0.028),
                (cx + sx * 0.562, cy + sy * 0.292, 0.075),
                (cx + sx * 0.548, cy + sy * 0.285, 0.135),
                (cx + sx * 0.520, cy + sy * 0.278, 0.195),
            ], 0.022, n=10)
    lot_pieds.build("B_baignoire_pieds", doux=True)

    # Bonde de fond et trop-plein chromés côté gauche.
    tours(
        "B_baignoire_bonde", (0.64, cy, 0.135),
        [(0.0, 0.002), (0.024, 0.002), (0.026, 0.005), (0.036, 0.005), (0.038, 0.0), (0.0, 0.0)],
        m["chrome"], n=18,
    )
    tours(
        "B_baignoire_grille", (0.64, cy, 0.136),
        [(0.0, 0.0), (0.022, 0.0), (0.022, 0.0025), (0.0, 0.0025)],
        m["acier"], n=14,
    )
    tube("B_baignoire_trop_plein", (0.294, cy, 0.455), (0.308, cy, 0.455), 0.030, m["chrome"], n=16)

    # Robinetterie mélangeuse chromée bien visible côté gauche de la cuve (x = 0.50).
    rx = 0.50
    for sx in (-0.085, 0.085):
        tours(
            f"B_bain_rosace_{sx:+.2f}", (rx + sx, 2.912, 0.72),
            [(0.0, 0.0), (0.032, 0.0), (0.028, 0.016), (0.014, 0.024), (0.0, 0.024)],
            m["chrome"], n=16, rot=(pi * 0.5, 0.0, 0.0),
        )
        tube(f"B_bain_raccord_{sx:+.2f}", (rx + sx, 2.892, 0.72), (rx + sx, 2.815, 0.72), 0.013, m["chrome"], n=10)
    tube("B_bain_corps", (rx - 0.105, 2.815, 0.72), (rx + 0.105, 2.815, 0.72), 0.021, m["chrome"], n=16)
    # Deux manettes latérales chromées + pastilles chaud/froid.
    for sx, col in ((-0.105, "mandarine"), (0.105, "turq")):
        sgn = -1.0 if sx < 0 else 1.0
        tube(f"B_bain_manette_{col}", (rx + sx, 2.815, 0.72), (rx + sx + sgn * 0.038, 2.815, 0.72), 0.024, m["chrome"], fin=0.020, n=14)
        tube(f"B_bain_pastille_{col}", (rx + sx + sgn * 0.037, 2.815, 0.72), (rx + sx + sgn * 0.042, 2.815, 0.72), 0.010, m[col], n=10)
    # Inverseur douche et bec verseur galbé au-dessus de la cuve.
    tube("B_bain_inverseur", (rx, 2.815, 0.735), (rx, 2.815, 0.785), 0.009, m["chrome"], n=10)
    ovale("B_bain_bouton", (rx, 2.815, 0.790), (0.015, 0.015, 0.010), m["chrome"], n=12, h=5)
    trait(
        "B_bain_bec",
        [
            (rx, 2.815, 0.714), (rx, 2.755, 0.712),
            (rx, 2.695, 0.700), (rx, 2.655, 0.672),
        ],
        0.013, m["chrome"], n=12,
    )
    tube("B_bain_mousseur", (rx, 2.655, 0.676), (rx, 2.650, 0.658), 0.014, m["chrome"], fin=0.012, n=12)

    # Barre murale de douche chromée, support coulissant, pommeau et flexible souple.
    tube("B_douche_barre", (rx, 2.852, 0.94), (rx, 2.852, 1.66), 0.011, m["chrome"], n=12)
    for bz in (0.96, 1.64):
        tube(f"B_douche_patte_{bz:.2f}", (rx, 2.912, bz), (rx, 2.852, bz), 0.010, m["chrome"], n=10)
        tours(
            f"B_douche_emb_{bz:.2f}", (rx, 2.912, bz),
            [(0.0, 0.0), (0.024, 0.0), (0.020, 0.014), (0.0, 0.014)],
            m["chrome"], n=14, rot=(pi * 0.5, 0.0, 0.0),
        )
    # Support coulissant + pommeau de douche incliné vers la baignoire.
    boite("B_douche_coulisse", (rx, 2.838, 1.36), (0.036, 0.048, 0.046), m["chrome"], bord=0.006)
    trait(
        "B_douche_manche",
        [(rx, 2.815, 1.28), (rx, 2.810, 1.36), (rx, 2.780, 1.44), (rx, 2.742, 1.472)],
        0.011, m["chrome"], n=12,
    )
    tours(
        "B_douche_pomme", (rx, 2.740, 1.470),
        [(0.0, 0.0), (0.014, 0.0), (0.046, 0.022), (0.048, 0.032), (0.042, 0.034), (0.0, 0.032)],
        m["chrome"], n=20, rot=(2.25, 0.0, 0.0),
    )
    tours(
        "B_douche_diffuseur", (rx, 2.714, 1.449),
        [(0.0, 0.0), (0.040, 0.0), (0.040, 0.004), (0.0, 0.004)],
        m["acier"], n=18, rot=(2.25, 0.0, 0.0),
    )
    # Tuyau flexible souple chromé en chaînette naturelle entre mitigeur et pommeau.
    pts_flex = []
    n_f = 28
    p0 = Vector((rx, 2.815, 0.695))
    p1 = Vector((rx + 0.14, 2.705, 0.455))
    p2 = Vector((rx + 0.18, 2.745, 0.960))
    p3 = Vector((rx, 2.815, 1.282))
    for i in range(n_f + 1):
        t = i / n_f
        u = 1.0 - t
        q = (u ** 3) * p0 + 3.0 * (u ** 2) * t * p1 + 3.0 * u * (t ** 2) * p2 + (t ** 3) * p3
        pts_flex.append(tuple(q))
    trait("B_douche_flexible", pts_flex, 0.0085, m["chrome"], n=10)

    # Pont de baignoire en bois posé à plat sur le rebord (z = 0.560) + éponge et flacon de sels.
    boite("B_pont_bain", (1.02, cy, 0.570), (0.17, 0.79, 0.020), m["bois"], bord=0.004)
    boite("B_pont_cale_av", (1.02, 2.150, 0.553), (0.15, 0.020, 0.016), m["bois"])
    boite("B_pont_cale_ar", (1.02, 2.790, 0.553), (0.15, 0.020, 0.016), m["bois"])
    ovale("B_bain_eponge", (1.02, 2.34, 0.606), (0.056, 0.042, 0.027), m["savon"], rot=(0.0, 0.0, 0.25), n=16, h=8)
    tours(
        "B_bain_sels", (1.02, 2.60, 0.580),
        [(0.0, 0.0), (0.036, 0.0), (0.038, 0.010), (0.038, 0.095), (0.022, 0.115), (0.022, 0.128), (0.0, 0.128)],
        m["turq"], n=16,
    )
    tours(
        "B_bain_sels_bouchon", (1.02, 2.60, 0.706),
        [(0.0, 0.0), (0.020, 0.0), (0.022, 0.024), (0.0, 0.026)],
        m["bois"], n=14,
    )


def _rideau_douche(m):
    """Tringle chromée en U ancrée au mur, anneaux et rideau plissé à motifs (classe 66)."""
    y_tr = 1.984
    z_tr = 1.880
    x_g, x_d = 0.22, 2.02

    # Tringle chromée en U ancrée au mur arrière à ses deux extrémités.
    pts_tr = [
        (x_g, 2.912, z_tr),
        (x_g, y_tr + 0.09, z_tr),
        (x_g + 0.025, y_tr + 0.025, z_tr),
        (x_g + 0.09, y_tr, z_tr),
        (x_d - 0.09, y_tr, z_tr),
        (x_d - 0.025, y_tr + 0.025, z_tr),
        (x_d, y_tr + 0.09, z_tr),
        (x_d, 2.912, z_tr),
    ]
    trait("B_tringle_douche", pts_tr, 0.013, m["chrome"], n=12)
    for x_emb in (x_g, x_d):
        tours(
            f"B_tringle_emb_{x_emb:.2f}", (x_emb, 2.912, z_tr),
            [(0.0, 0.0), (0.032, 0.0), (0.026, 0.018), (0.0, 0.018)],
            m["chrome"], n=16, rot=(pi * 0.5, 0.0, 0.0),
        )

    # Rideau plissé tiré vers la droite (x in [1.32, 1.97]), accroché aux anneaux.
    x0, x1 = 1.32, 1.97
    z_top, z_bot = 1.824, 0.240
    n_anneaux = 11

    lot_ann = _Lot(m["chrome"])
    for k in range(n_anneaux):
        xk = x0 + (x1 - x0) * k / (n_anneaux - 1)
        # Anneau dans le plan YZ entourant réellement la tringle et descendant jusqu'à z_top.
        zc_a = (z_tr + 0.015 + z_top - 0.004) * 0.5
        rz_a = (z_tr + 0.015 - (z_top - 0.004)) * 0.5
        ry_a = 0.025
        ring_pts = [
            (xk, y_tr + ry_a * cos(tau * i / 14), zc_a + rz_a * sin(tau * i / 14))
            for i in range(14)
        ]
        lot_ann.tube_path(ring_pts, 0.0038, n=6, ferme=True)
    lot_ann.build("B_rideau_anneaux", doux=True)

    # Grille unique de sommets partagés exactement entre le tissu et ses motifs (classe 66).
    nu, nv = 104, 144
    grid = []
    for ui in range(nu + 1):
        u = ui / nu
        row = []
        for vi in range(nv + 1):
            v = vi / nv
            z = z_top - (z_top - z_bot) * v
            amp = 0.032 * (1.0 - exp(-v * 4.5))
            plis = amp * cos((n_anneaux - 1) * pi * u)
            vague = 0.007 * sin(3.0 * tau * u + 0.8 * v) * v
            y = y_tr + plis + vague
            # Léger resserrement naturel du drapé vers le côté droit.
            x = x0 + (x1 - x0) * u + 0.018 * sin(pi * v) * (1.0 - 0.55 * u)
            row.append((x, y, z))
        grid.append(row)

    lot_base = _Lot(m["rid"])
    lot_or = _Lot(m["rid_o"])
    lot_ja = _Lot(m["rid_j"])
    lot_tu = _Lot(m["rid_t"])

    def _choisir_lot(uc, vc):
        if 0.885 < vc < 0.912:
            return lot_ja
        if 0.922 < vc < 0.948:
            return lot_or
        if 0.05 < vc < 0.84:
            # Motif années 70 : fleurs mod à 6 pétales en quinconce + pastilles turquoise.
            fy = vc * 5.2
            row_i = int(fy)
            fx = uc * 3.0 + (0.5 if row_i % 2 == 1 else 0.0)
            du = (fx % 1.0) - 0.5
            dv = (fy % 1.0) - 0.5
            r = hypot(du, dv)
            ang = atan2(dv, du)
            if r < 0.125:
                return lot_tu if row_i % 2 == 0 else lot_or
            if r < 0.255 + 0.105 * cos(6.0 * ang):
                return lot_or if row_i % 2 == 0 else lot_ja
            if hypot(abs(du) - 0.5, abs(dv) - 0.5) < 0.115:
                return lot_tu
        return lot_base

    for ui in range(nu):
        for vi in range(nv):
            uc = (ui + 0.5) / nu
            vc = (vi + 0.5) / nv
            lot = _choisir_lot(uc, vc)
            p00 = grid[ui][vi]
            p10 = grid[ui + 1][vi]
            p11 = grid[ui + 1][vi + 1]
            p01 = grid[ui][vi + 1]
            lot.quad(p00, p01, p11, p10)

    lot_base.build("B_rideau", doux=True)
    lot_or.build("B_rideau_motif_mandarine", doux=True)
    lot_ja.build("B_rideau_motif_jade", doux=True)
    lot_tu.build("B_rideau_motif_turquoise", doux=True)


def _contour_lavabo(cx, cy, back_y, rx, ry, z, n=44, p_av=2.3, p_ar=5.2):
    """Contour en D lisse et C1-continu pour le lavabo en porcelaine."""
    pts = []
    for i in range(n):
        th = tau * i / n
        c, s = cos(th), sin(th)
        if s >= 0.0:
            d = (abs(c) ** p_ar + abs(s) ** p_ar) ** (1.0 / p_ar)
            u, v = c / d, s / d
            pts.append((cx + rx * u, cy + (back_y - cy) * v, z))
        else:
            d = (abs(c) ** p_av + abs(s) ** p_av) ** (1.0 / p_av)
            u, v = c / d, s / d
            pts.append((cx + rx * u, cy + ry * v, z))
    return pts


def _lavabo_miroir_appliques(m):
    """Lavabo creux sur pied, robinet à 2 manettes, porte-savon, miroir encadré et 2 néons."""
    cx = -1.70

    # Vasque en porcelaine creuse d'un seul tenant, adossée au mur arrière (y = 2.912).
    # Chaque section : (cy, back_y, rx, ry, z).
    sections = [
        (2.710, 2.860, 0.000, 0.000, 0.640),
        (2.710, 2.860, 0.140, 0.130, 0.642),
        (2.695, 2.890, 0.220, 0.185, 0.680),
        (2.685, 2.905, 0.278, 0.220, 0.740),
        (2.680, 2.912, 0.304, 0.236, 0.802),
        (2.680, 2.912, 0.312, 0.242, 0.828),
        (2.680, 2.912, 0.305, 0.236, 0.840),
        (2.650, 2.845, 0.275, 0.186, 0.840),
        (2.620, 2.775, 0.246, 0.140, 0.838),
        (2.620, 2.765, 0.236, 0.132, 0.824),
        (2.622, 2.752, 0.218, 0.120, 0.775),
        (2.624, 2.732, 0.180, 0.098, 0.720),
        (2.625, 2.705, 0.122, 0.068, 0.686),
        (2.625, 2.665, 0.055, 0.036, 0.678),
        (2.625, 2.625, 0.000, 0.000, 0.676),
    ]
    lot_lav = _Lot(m["porc"])
    rings = []
    for cy_s, by_s, rx, ry, z in sections:
        if rx < 1e-6:
            rings.append([(cx, cy_s, z)])
        else:
            rings.append(_contour_lavabo(cx, cy_s, by_s, rx, ry, z, n=44))
    lot_lav.loft(rings)
    lot_lav.build("B_lavabo_vasque", doux=True)

    # Dosseret arrière du lavabo collé au mur.
    boite("B_lavabo_dosseret", (cx, 2.902, 0.858), (0.60, 0.022, 0.042), m["porc"], bord=0.005)

    # Pied galbé en porcelaine reposant à z = 0 et encastré sous la vasque.
    tours(
        "B_lavabo_pied", (cx, 2.735, 0.0),
        [
            (0.0, 0.0), (0.148, 0.0), (0.148, 0.024), (0.130, 0.042),
            (0.114, 0.090), (0.088, 0.260), (0.084, 0.420),
            (0.102, 0.575), (0.122, 0.652), (0.0, 0.652),
        ],
        m["porc"], n=28,
    )
    # Siphon chromé discret reliant le fond de cuve au mur arrière.
    trait(
        "B_lavabo_siphon",
        [(cx, 2.635, 0.650), (cx, 2.635, 0.555), (cx, 2.710, 0.555), (cx, 2.912, 0.555)],
        0.017, m["chrome"], n=10,
    )
    # Bonde chromée et trop-plein dans la cuve.
    tours(
        "B_lavabo_bonde", (cx, 2.625, 0.676),
        [(0.0, 0.002), (0.018, 0.002), (0.020, 0.004), (0.029, 0.004), (0.031, 0.0), (0.0, 0.0)],
        m["chrome"], n=16,
    )
    tours(
        "B_lavabo_bonde_fond", (cx, 2.625, 0.677),
        [(0.0, 0.0), (0.017, 0.0), (0.017, 0.002), (0.0, 0.002)],
        m["acier"], n=12,
    )
    tube("B_lavabo_trop_plein", (cx, 2.752, 0.790), (cx, 2.764, 0.790), 0.012, m["chrome"], n=12)

    # Robinet col de cygne et ses deux manettes en croix années 70 (chaud/froid).
    y_rob = 2.838
    tours(
        "B_lavabo_rob_base", (cx, y_rob, 0.840),
        [(0.0, 0.0), (0.026, 0.0), (0.024, 0.012), (0.016, 0.024), (0.015, 0.068), (0.0, 0.068)],
        m["chrome"], n=16,
    )
    trait(
        "B_lavabo_bec",
        [
            (cx, y_rob, 0.900), (cx, y_rob - 0.018, 0.945),
            (cx, y_rob - 0.065, 0.958), (cx, y_rob - 0.118, 0.938),
            (cx, y_rob - 0.135, 0.905),
        ],
        0.010, m["chrome"], n=12,
    )
    for dx, col in ((-0.105, "mandarine"), (0.105, "turq")):
        mx = cx + dx
        tours(
            f"B_lavabo_man_{col}", (mx, y_rob, 0.840),
            [(0.0, 0.0), (0.024, 0.0), (0.020, 0.016), (0.013, 0.044), (0.016, 0.056), (0.0, 0.058)],
            m["chrome"], n=14,
        )
        # Croisillon chromé à 4 branches.
        tube(f"B_lavabo_croix_x_{col}", (mx - 0.032, y_rob, 0.890), (mx + 0.032, y_rob, 0.890), 0.006, m["chrome"], n=8)
        tube(f"B_lavabo_croix_y_{col}", (mx, y_rob - 0.032, 0.890), (mx, y_rob + 0.032, 0.890), 0.006, m["chrome"], n=8)
        ovale(f"B_lavabo_past_{col}", (mx, y_rob, 0.898), (0.008, 0.008, 0.004), m[col], n=10, h=4)

    # Porte-savon creux en céramique et savon posé dedans sur la plage droite du lavabo.
    sx, sy = cx + 0.232, 2.828
    lot_ps = _Lot(m["porc_j"])
    ps_prof = [
        (0.0, 0.0, 0.840), (0.046, 0.030, 0.840), (0.056, 0.038, 0.854),
        (0.052, 0.035, 0.858), (0.045, 0.030, 0.856), (0.036, 0.023, 0.845),
        (0.0, 0.0, 0.844),
    ]
    ps_rings = []
    for rx_p, ry_p, z_p in ps_prof:
        if rx_p < 1e-6:
            ps_rings.append([(sx, sy, z_p)])
        else:
            ps_rings.append([
                (sx + rx_p * cos(tau * i / 22), sy + ry_p * sin(tau * i / 22), z_p)
                for i in range(22)
            ])
    lot_ps.loft(ps_rings)
    lot_ps.build("B_porte_savon", doux=True)
    ovale("B_savon", (sx, sy, 0.857), (0.038, 0.024, 0.013), m["savon"], rot=(0.0, 0.0, 0.22), n=18, h=8)

    # Miroir encadré au-dessus du lavabo (x=-1.70, z=1.02..1.76), reflétant la fenêtre.
    mz = 1.39
    mw, mh = 0.68, 0.74
    cad = 0.042
    boite("B_miroir_cadre_g", (cx - mw * 0.5 + cad * 0.5, 2.893, mz), (cad, 0.038, mh), m["bois"], bord=0.005)
    boite("B_miroir_cadre_d", (cx + mw * 0.5 - cad * 0.5, 2.893, mz), (cad, 0.038, mh), m["bois"], bord=0.005)
    boite("B_miroir_cadre_h", (cx, 2.893, mz + mh * 0.5 - cad * 0.5), (mw - 2.0 * cad + 0.002, 0.038, cad), m["bois"], bord=0.005)
    boite("B_miroir_cadre_b", (cx, 2.893, mz - mh * 0.5 + cad * 0.5), (mw - 2.0 * cad + 0.002, 0.038, cad), m["bois"], bord=0.005)
    # Filet intérieur chromé et glace miroir (classe 70) sans face coplanaire.
    boite("B_miroir_filet_g", (cx - mw * 0.5 + cad + 0.004, 2.892, mz), (0.008, 0.016, mh - 2.0 * cad), m["chrome"])
    boite("B_miroir_filet_d", (cx + mw * 0.5 - cad - 0.004, 2.892, mz), (0.008, 0.016, mh - 2.0 * cad), m["chrome"])
    boite("B_miroir_filet_h", (cx, 2.892, mz + mh * 0.5 - cad - 0.004), (mw - 2.0 * cad - 0.016, 0.016, 0.008), m["chrome"])
    boite("B_miroir_filet_b", (cx, 2.892, mz - mh * 0.5 + cad + 0.004), (mw - 2.0 * cad - 0.016, 0.016, 0.008), m["chrome"])
    boite("B_miroir_glace", (cx, 2.898, mz), (mw - 2.0 * cad - 0.012, 0.010, mh - 2.0 * cad - 0.012), m["miroir"])

    # Deux appliques néon verticales visibles encadrant le miroir (z = 1.15..1.63).
    for idx, ax in enumerate((-2.14, -1.26)):
        boite(f"B_applique_platine_{idx}", (ax, 2.901, mz), (0.052, 0.022, 0.46), m["chrome"], bord=0.004)
        for sz in (-0.21, 0.21):
            boite(f"B_applique_cap_{idx}_{sz:+.2f}", (ax, 2.866, mz + sz), (0.044, 0.056, 0.042), m["chrome"], bord=0.005)
        tube(f"B_applique_neon_{idx}", (ax, 2.852, mz - 0.192), (ax, 2.852, mz + 0.192), 0.016, m["neon"], n=16)


def _etagere_angle(m):
    """Étagère murale près de l'angle gauche avec flacons, shampooing, brosse et gobelet."""
    z_top = 1.280
    # Tablette fixée au mur gauche (y in [1.86, 2.62]) au-dessus de la frise.
    boite("B_etagere_tablette", (-2.561, 2.24, z_top - 0.012), (0.182, 0.76, 0.024), m["bois_c"], bord=0.004)
    # Deux équerres chromées ancrées dans le mur gauche.
    for idx, ey in enumerate((1.98, 2.50)):
        boite(f"B_etagere_eq_v{idx}", (-2.646, ey, z_top - 0.082), (0.014, 0.024, 0.120), m["chrome"], bord=0.002)
        boite(f"B_etagere_eq_h{idx}", (-2.575, ey, z_top - 0.030), (0.145, 0.024, 0.014), m["chrome"], bord=0.002)
        trait(
            f"B_etagere_eq_d{idx}",
            [(-2.642, ey, z_top - 0.130), (-2.520, ey, z_top - 0.032)],
            0.006, m["chrome"], n=8,
        )
    # Garde-corps fin chromé sur le bord avant de l'étagère.
    tube("B_etagere_barre", (-2.482, 1.89, z_top + 0.038), (-2.482, 2.59, z_top + 0.038), 0.0045, m["chrome"], n=8)
    for idx, py in enumerate((1.89, 2.59)):
        tube(f"B_etagere_poteau_{idx}", (-2.482, py, z_top), (-2.482, py, z_top + 0.042), 0.005, m["chrome"], n=8)

    # 1. Grand flacon de shampooing mandarine galbé à bouchon crème.
    tours(
        "B_shampooing_corps", (-2.558, 1.97, z_top),
        [
            (0.0, 0.0), (0.033, 0.0), (0.036, 0.025), (0.032, 0.100),
            (0.037, 0.150), (0.030, 0.175), (0.015, 0.186), (0.0, 0.186),
        ],
        m["mandarine"], n=18,
    )
    tours(
        "B_shampooing_bouchon", (-2.558, 1.97, z_top + 0.184),
        [(0.0, 0.0), (0.017, 0.0), (0.017, 0.028), (0.014, 0.032), (0.0, 0.032)],
        m["creme"], n=14,
    )

    # 2. Flacon cylindrique turquoise à col chromé et bouchon boule.
    tours(
        "B_flacon_turq", (-2.568, 2.085, z_top),
        [
            (0.0, 0.0), (0.028, 0.0), (0.028, 0.125),
            (0.013, 0.145), (0.013, 0.156), (0.0, 0.156),
        ],
        m["turq"], n=18,
    )
    tours(
        "B_flacon_turq_col", (-2.568, 2.085, z_top + 0.150),
        [(0.0, 0.0), (0.0145, 0.0), (0.0145, 0.014), (0.0, 0.014)],
        m["chrome"], n=14,
    )
    ovale("B_flacon_turq_bouchon", (-2.568, 2.085, z_top + 0.174), (0.015, 0.015, 0.015), m["creme"], n=14, h=6)

    # 3. Flacon de lotion corail à épaules arrondies et bouchon chromé.
    tours(
        "B_flacon_corail", (-2.548, 2.195, z_top),
        [
            (0.0, 0.0), (0.030, 0.0), (0.032, 0.075),
            (0.026, 0.098), (0.012, 0.112), (0.0, 0.112),
        ],
        m["corail"], n=18,
    )
    tours(
        "B_flacon_corail_bouchon", (-2.548, 2.195, z_top + 0.110),
        [(0.0, 0.0), (0.014, 0.0), (0.014, 0.026), (0.0, 0.026)],
        m["chrome"], n=14,
    )

    # 4. Petit pot crème à couvercle mandarine.
    tours(
        "B_pot_creme", (-2.570, 2.300, z_top),
        [(0.0, 0.0), (0.032, 0.0), (0.034, 0.014), (0.034, 0.056), (0.029, 0.064), (0.0, 0.064)],
        m["porc"], n=18,
    )
    tours(
        "B_pot_couvercle", (-2.570, 2.300, z_top + 0.062),
        [(0.0, 0.0), (0.031, 0.0), (0.031, 0.018), (0.028, 0.021), (0.0, 0.021)],
        m["mandarine"], n=16,
    )

    # 5. Gobelet creux en céramique jade avec deux brosses à dents dedans.
    gx, gy = -2.552, 2.415
    tours(
        "B_gobelet", (gx, gy, z_top),
        [
            (0.0, 0.0), (0.030, 0.0), (0.037, 0.094), (0.036, 0.098),
            (0.032, 0.098), (0.031, 0.094), (0.025, 0.010), (0.0, 0.008),
        ],
        m["porc_j"], n=22,
    )
    # Deux brosses à dents posées au fond du gobelet (z_top + 0.010) et appuyées au rebord.
    for idx, (col, d0, d1) in enumerate((
        ("mandarine", (-0.009, -0.008), (0.019, -0.024)),
        ("turq", (0.008, 0.007), (-0.016, 0.024)),
    )):
        p_bas = (gx + d0[0], gy + d0[1], z_top + 0.011)
        p_haut = (gx + d1[0], gy + d1[1], z_top + 0.162)
        tube(f"B_brosse_dent_{idx}", p_bas, p_haut, 0.0042, m[col], fin=0.0036, n=8)
        # Tête de poils au sommet de la brosse.
        v_dir = (Vector(p_haut) - Vector(p_bas)).normalized()
        p_tete = Vector(p_haut) - v_dir * 0.012 + Vector((0.004 if idx == 0 else -0.004, 0.0, 0.0))
        boite(f"B_brosse_poils_{idx}", tuple(p_tete), (0.009, 0.008, 0.020), m["poil"])

    # 6. Brosse à cheveux ovale en bois posée à plat sur l'étagère (z = z_top).
    bx, by = -2.548, 2.535
    ovale("B_brosse_corps", (bx, by, z_top + 0.010), (0.036, 0.056, 0.010), m["bois"], rot=(0.0, 0.0, -0.20), n=18, h=6)
    ovale("B_brosse_coussin", (bx, by, z_top + 0.020), (0.028, 0.044, 0.009), m["poil"], rot=(0.0, 0.0, -0.20), n=16, h=5)
    trait(
        "B_brosse_manche",
        [
            (bx - 0.008, by - 0.046, z_top + 0.009),
            (bx - 0.016, by - 0.088, z_top + 0.009),
            (bx - 0.024, by - 0.126, z_top + 0.009),
        ],
        0.009, m["bois"], n=10,
    )


def _textiles_et_panier(m):
    """Porte-serviette mural + serviette plissée, serviette froissée au sol, tapis et panier tressé."""
    # 1. Porte-serviette chromé solidement fixé au mur arrière (x = -0.34..+0.16, z = 1.02).
    z_ps = 1.020
    y_ps = 2.826
    for idx, px in enumerate((-0.34, 0.16)):
        tours(
            f"B_ps_rosace_{idx}", (px, 2.912, z_ps),
            [(0.0, 0.0), (0.028, 0.0), (0.024, 0.014), (0.011, 0.020), (0.0, 0.020)],
            m["chrome"], n=16, rot=(pi * 0.5, 0.0, 0.0),
        )
        tube(f"B_ps_bras_{idx}", (px, 2.894, z_ps), (px, y_ps, z_ps), 0.009, m["chrome"], n=10)
    tube("B_ps_barre", (-0.365, y_ps, z_ps), (0.185, y_ps, z_ps), 0.010, m["chrome"], n=12)

    # Serviette de bain plissée enroulée autour de la barre et pendante devant et derrière.
    nu_s, nv_s = 28, 34
    grid_s = []
    tx0, tx1 = -0.28, 0.10
    for ui in range(nu_s + 1):
        u = ui / nu_s
        x = tx0 + (tx1 - tx0) * u
        row = []
        for vi in range(nv_s + 1):
            v = vi / nv_s
            # Parcours : bas arrière (v=0) -> arc sur la barre (v=0.45..0.55) -> bas avant (v=1).
            if v < 0.44:
                t = v / 0.44
                z = 0.56 + (z_ps - 0.56) * t
                pli = 0.012 * (1.0 - t) * sin(4.0 * pi * u + 0.5)
                y = y_ps + 0.016 + 0.006 * (1.0 - t) + pli
            elif v <= 0.56:
                a = pi * (v - 0.44) / 0.12
                r_arc = 0.0165 + 0.002 * sin(4.0 * pi * u)
                y = y_ps + r_arc * cos(a)
                z = z_ps + r_arc * sin(a)
            else:
                t = (v - 0.56) / 0.44
                z = z_ps - (z_ps - 0.48) * t
                pli = 0.016 * t * sin(4.5 * pi * u + 0.3) + 0.006 * t * cos(9.0 * pi * u)
                y = y_ps - 0.016 - 0.008 * t + pli
            row.append((x, y, z))
        grid_s.append(row)

    lot_sv = _Lot(m["towel_j"])
    lot_sb = _Lot(m["creme"])
    for ui in range(nu_s):
        for vi in range(nv_s):
            vc = (vi + 0.5) / nv_s
            lot = lot_sb if (0.87 < vc < 0.93 or 0.07 < vc < 0.13) else lot_sv
            lot.quad(grid_s[ui][vi], grid_s[ui + 1][vi], grid_s[ui + 1][vi + 1], grid_s[ui][vi + 1])
    lot_sv.build("B_serviette_suspendue", doux=True)
    lot_sb.build("B_serviette_suspendue_bande", doux=True)

    # 2. Serviette froissée posée au sol (z >= 0.001, côté gauche dans la lumière de la fenêtre).
    cx_f, cy_f = -1.10, -.18
    ang_f = 0.42
    ca, sa = cos(ang_f), sin(ang_f)
    nx_f, ny_f = 42, 42
    grid_f = []
    for ix in range(nx_f + 1):
        u = ix / nx_f
        lx0 = (u - 0.5) * 0.56
        row = []
        for iy in range(ny_f + 1):
            v = iy / ny_f
            ly0 = (v - 0.5) * 0.42
            # Contour souple légèrement froissé vers l'intérieur.
            lx = lx0 + 0.022 * sin(3.0 * pi * v + 0.4) * (0.4 + 0.6 * abs(u - 0.5))
            ly = ly0 + 0.018 * cos(2.5 * pi * u - 0.3) * (0.4 + 0.6 * abs(v - 0.5))
            # Enveloppe qui retombe proprement sur le carrelage tout autour du périmètre.
            bord = sin(pi * u) * sin(pi * v)
            env = bord ** 0.55
            cretes = (
                0.030 * (0.5 + 0.5 * sin(2.4 * pi * u + 1.8 * pi * v))
                + 0.018 * (0.5 + 0.5 * cos(4.2 * pi * u - 2.6 * pi * v + 0.8))
                + 0.012 * exp(-((u - 0.36) ** 2 + (v - 0.58) ** 2) * 18.0)
            )
            pli = 0.044 * exp(-((u - .41 + .11 * sin(6.2*v)) / .094)**2)
            lisiere = 0.011 * (1.0 - bord) * sin(3.0*pi*u + 1.2*v)**4
            z = 0.001 + env * (0.013 + cretes + pli) + lisiere
            wx = cx_f + lx * ca - ly * sa
            wy = cy_f + lx * sa + ly * ca
            row.append((wx, wy, z))
        grid_f.append(row)

    lot_f1 = _Lot(m["towel_o"])
    lot_f2 = _Lot(m["towel"])
    for ix in range(nx_f):
        for iy in range(ny_f):
            vc = (iy + 0.5) / ny_f
            lot = lot_f2 if .05 < vc < .09 or .12 < vc < .17 or .80 < vc < .87 else lot_f1
            lot.quad(grid_f[ix][iy], grid_f[ix + 1][iy], grid_f[ix + 1][iy + 1], grid_f[ix][iy + 1])
    lot_f1.build("B_serviette_sol", doux=True)
    lot_f2.build("B_serviette_sol_bande", doux=True)

    # 3. Tapis de bain côtelé années 70 devant la baignoire (x = 0.90, y = 1.72, posé à z = 0).
    boite("B_tapis_bain", (0.90, 1.72, 0.0055), (0.72, 0.44, 0.011), m["towel_o"], bord=0.004)
    lot_tap = _Lot(m["towel"])
    for k in range(6):
        ty = 1.545 + k * 0.070
        lot_tap.box((0.90, ty, 0.0112), (0.66, 0.016, 0.003))
    lot_tap.build("B_tapis_bain_cotes")

    # 4. Petit panier tressé en osier avec linge au sol à droite.
    px, py = 1.09, .65
    rx_b, ry_b = 0.155, 0.138
    rx_t, ry_t = 0.198, 0.174
    h_pan = 0.335

    # Fond et doublure intérieure sombre pour éviter tout jour à travers le tressage.
    lot_int = _Lot(m["osier_f"])
    int_rings = [[(px, py, 0.002)]]
    for s in (0.0, 0.04, 0.35, 0.70, 0.98):
        rx_s = (rx_b + (rx_t - rx_b) * s) - 0.007
        ry_s = (ry_b + (ry_t - ry_b) * s) - 0.007
        int_rings.append([
            (px + rx_s * cos(tau * i / 28), py + ry_s * sin(tau * i / 28), 0.002 + s * (h_pan - 0.008))
            for i in range(28)
        ])
    lot_int.loft(int_rings)
    lot_int.build("B_panier_fond", doux=True)

    # 16 montants verticaux en osier foncé.
    n_mont = 16
    lot_mont = _Lot(m["osier_f"])
    for k in range(n_mont):
        th = tau * k / n_mont
        c, s = cos(th), sin(th)
        pts_m = [
            (
                px + (rx_b + (rx_t - rx_b) * t) * c,
                py + (ry_b + (ry_t - ry_b) * t) * s,
                0.004 + t * (h_pan - 0.006),
            )
            for t in (0.0, 0.25, 0.5, 0.75, 1.0)
        ]
        lot_mont.tube_path(pts_m, 0.0055, n=6)
    lot_mont.build("B_panier_montants", doux=True)

    # 11 brins horizontaux tressés alternativement dedans/dehors + bordure tressée et 2 anses.
    lot_tr = _Lot(m["osier"])
    n_seg = 48
    for r_idx in range(11):
        t = (r_idx + 0.5) / 11.0
        zr = 0.012 + t * (h_pan - 0.028)
        rx_r = rx_b + (rx_t - rx_b) * t
        ry_r = ry_b + (ry_t - ry_b) * t
        phase = pi if r_idx % 2 == 1 else 0.0
        pts_r = []
        for i in range(n_seg):
            th = tau * i / n_seg
            ond = 0.0042 * cos(n_mont * th + phase)
            pts_r.append((px + (rx_r + ond) * cos(th), py + (ry_r + ond) * sin(th), zr))
        lot_tr.tube_path(pts_r, 0.0085, n=6, ferme=True)
    # Bordure supérieure épaisse.
    pts_bord = [
        (px + rx_t * cos(tau * i / 36), py + ry_t * sin(tau * i / 36), h_pan)
        for i in range(36)
    ]
    lot_tr.tube_path(pts_bord, 0.013, n=8, ferme=True)
    # Deux anses latérales arquées.
    for sx in (-1.0, 1.0):
        anse = [
            (px + sx * (rx_t + 0.004 * sin(pi * t)), py + (-0.055 + 0.110 * t), h_pan + 0.048 * sin(pi * t))
            for t in (0.0, 0.2, 0.4, 0.6, 0.8, 1.0)
        ]
        lot_tr.tube_path(anse, 0.009, n=8)
    lot_tr.build("B_panier_tressage", doux=True)

    # Linge froissé dans le panier (crème + mandarine + pan jade débordant sur le bord).
    def _linge_tas(nom, cx_l, cy_l, z_l, rx_l, ry_l, h_l, mat_l, phase):
        nu_l, nv_l = 16, 12
        rings_l = []
        for iv in range(nv_l + 1):
            t = iv / nv_l
            if iv == nv_l:
                rings_l.append([(cx_l, cy_l, z_l + h_l)])
                continue
            r_sc = cos(t * pi * 0.5)
            z_r = z_l + h_l * sin(t * pi * 0.5)
            sec = []
            for iu in range(nu_l):
                th = tau * iu / nu_l
                pl = 1.0 + 0.12 * sin(3.0 * th + phase) + 0.08 * cos(5.0 * th - phase)
                dz = 0.014 * sin(4.0 * th + 2.0 * t + phase) * (1.0 - t)
                sec.append((cx_l + rx_l * r_sc * pl * cos(th), cy_l + ry_l * r_sc * pl * sin(th), z_r + dz))
            rings_l.append(sec)
        lot_l = _Lot(mat_l)
        lot_l.loft(rings_l)
        lot_l.build(nom, doux=True)

    _linge_tas("B_panier_linge_creme", px - 0.03, py + 0.02, 0.275, 0.140, 0.125, 0.115, m["towel"], 0.4)
    _linge_tas("B_panier_linge_mandarine", px + 0.05, py - 0.02, 0.285, 0.115, 0.105, 0.095, m["towel_o"], 1.9)

    # Pan de serviette jade qui retombe souplement par-dessus le bord avant-gauche du panier.
    g_pan = []
    for ui in range(13):
        u = ui / 12.0
        th = -1.97 + (u - 0.5) * 0.82
        c, s = cos(th), sin(th)
        row = []
        for vi in range(15):
            v = vi / 14.0
            if v < 0.35:
                t = v / 0.35
                rad_x = rx_t * (0.55 + 0.48 * t)
                rad_y = ry_t * (0.55 + 0.48 * t)
                z = 0.384 + 0.019 * sin(t * pi * 1.55)
            else:
                t = (v - 0.35) / 0.65
                rad_x = rx_t * (1.06 + 0.06 * t) + 0.010 * sin(3.0 * pi * u) * t
                rad_y = ry_t * (1.06 + 0.06 * t) + 0.010 * sin(3.0 * pi * u) * t
                z = 0.362 - 0.171 * t + 0.012 * cos(2.0 * pi * u) * t
            row.append((px + rad_x * c, py + rad_y * s, z))
        g_pan.append(row)
    _grille("B_panier_linge_jade", g_pan, m["towel_j"], doux=True)


def bains():
    """Construit toute la géométrie de la salle de bains années 70."""
    rng = Random(7070)
    m = _materiaux()
    _carrelage_sol(m)
    _murs_et_faience(rng, m)
    _fenetre_et_radiateur(m)
    _baignoire_et_douche(m)
    _rideau_douche(m)
    _lavabo_miroir_appliques(m)
    _etagere_angle(m)
    _textiles_et_panier(m)


def eclairage(jour):
    """Éclairage architectural du lieu (les sources du sujet restent dans lumieres())."""
    if jour:
        # Soleil du matin entrant par la fenêtre à 9 carreaux sur le mur gauche.
        source("L_bains_soleil", (-2.44, 1.04, 1.28), "ffe0ad", 145, taille=0.52,
               vers=(0.65, 1.85, 0.32)).visible_glossy = False
        source("L_bains_ciel_fenetre", (-2.38, 1.04, 1.18), "d6eeff", 52, taille=0.95,
               vers=(-0.25, 2.15, 0.95)).visible_glossy = False
        source("L_bains_rebond_sol", (-0.75, 1.15, 0.24), "f4e6d2", 18, taille=1.15, vers=(0.35, 2.35, 1.25))
        # Appliques néon très discrètes de jour, orientées hors de l'axe du miroir.
        source("L_bains_neon_g", (-2.14, 2.78, 1.39), "c8ecff", 3.0, taille=0.30, vers=(-1.75, 2.15, 0.72))
        source("L_bains_neon_d", (-1.26, 2.78, 1.39), "c8ecff", 3.0, taille=0.30, vers=(-0.95, 2.15, 0.72))
    else:
        # Ambiance nocturne froide et inquiétante : néons blafards + lueur bleutée à la fenêtre.
        # Aucune lumière ponctuelle face au miroir : sources directionnelles à côté du cadre.
        source("L_bains_neon_g", (-2.14, 2.76, 1.39), "9ce2ff", 19, taille=0.34, vers=(-1.72, 2.02, 0.70))
        source("L_bains_neon_d", (-1.26, 2.76, 1.39), "9ce2ff", 19, taille=0.34, vers=(-0.82, 2.02, 0.70))
        source("L_bains_lune_fenetre", (-2.44, 1.04, 1.24), "6ea2d8", 30, taille=0.65,
               vers=(0.55, 1.95, 0.35)).visible_glossy = False
        source("L_bains_baignoire_froid", (1.05, 2.10, 2.28), "78b2c6", 12, taille=1.20, vers=(1.05, 2.42, 0.35))
        source("L_bains_retour", (1.63, .13, 1.4), "adcdff", 20, 1.35, (1.1, 1.6, .35))
