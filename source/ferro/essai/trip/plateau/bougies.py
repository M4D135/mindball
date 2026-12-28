"""Salle de méditation circulaire aux bougies pour MINDBALL.

Création originale CC0 1.0, sans inscription. Mesures en mètres, Z vertical.
"""
from math import cos, exp, pi, radians, sin, sqrt, tau
from random import Random

from atelier import mat, objet, ovale, ruban, source, tours, trait, tube

_CX, _CY = 0.0, 0.40
_SALLE_X, _SALLE_Y = 0.0, 0.25
_R_MUR = 3.38
_Z_SOL = -0.0030
_Z_TAPIS = 0.0

_TH_BAIE = radians(138.0)
_BAIE_W = 0.56
_BAIE_SILL = 0.20
_BAIE_IMP = 0.96
_BAIE_APEX = 1.58
_ARC_H = _BAIE_APEX - _BAIE_IMP
_ARC_C = (_ARC_H * _ARC_H - _BAIE_W * _BAIE_W) / (2.0 * _BAIE_W)
_ARC_R = _BAIE_W + _ARC_C


class _Lot:
    """Accumulateur de géométrie monotone (faces à 3 ou 4 sommets)."""

    def __init__(self, m):
        self.m = m
        self.p = []
        self.f = []

    def add(self, pts, faces):
        if not pts:
            return
        b = len(self.p)
        self.p.extend(pts)
        self.f.extend(tuple(i + b for i in fc) for fc in faces)

    def tri(self, a, b, c):
        self.add([a, b, c], [(0, 1, 2)])

    def quad(self, a, b, c, d):
        self.add([a, b, c, d], [(0, 1, 2, 3)])

    def grid(self, rows, close_u=False, flip=False):
        nu = len(rows)
        nv = len(rows[0])
        b = len(self.p)
        for row in rows:
            self.p.extend(row)
        imax = nu if close_u else nu - 1
        for i in range(imax):
            i2 = (i + 1) % nu
            for j in range(nv - 1):
                a = b + i * nv + j
                c = b + i2 * nv + j
                d = b + i2 * nv + j + 1
                e = b + i * nv + j + 1
                self.f.append((a, e, d, c) if flip else (a, c, d, e))

    def ring(self, cx, cy, z, ri, ro, n=96):
        b = len(self.p)
        for i in range(n):
            a = tau * i / n
            self.p.append((cx + ri * cos(a), cy + ri * sin(a), z))
        for i in range(n):
            a = tau * i / n
            self.p.append((cx + ro * cos(a), cy + ro * sin(a), z))
        for i in range(n):
            j = (i + 1) % n
            self.f.append((b + i, b + n + i, b + n + j, b + j))

    def disk(self, cx, cy, z, r, n=48, flip=False):
        b = len(self.p)
        self.p.append((cx, cy, z))
        for i in range(n):
            a = tau * i / n
            self.p.append((cx + r * cos(a), cy + r * sin(a), z))
        for i in range(n):
            j = (i + 1) % n
            if flip:
                self.f.append((b, b + 1 + j, b + 1 + i))
            else:
                self.f.append((b, b + 1 + i, b + 1 + j))

    def build(self, nom, doux=False):
        if self.p:
            return objet(nom, self.p, self.f, self.m, doux)
        return None


def _rot_xy(x, y, a):
    ca, sa = cos(a), sin(a)
    return x * ca - y * sa, x * sa + y * ca


def _baie_pt(u, v_prof, z):
    nx, ny = cos(_TH_BAIE), sin(_TH_BAIE)
    tx, ty = sin(_TH_BAIE), -cos(_TH_BAIE)
    wx = _SALLE_X + _R_MUR * nx
    wy = _SALLE_Y + _R_MUR * ny
    return (wx + u * tx + v_prof * nx, wy + u * ty + v_prof * ny, z)


def _ogive_u(z):
    if z <= _BAIE_IMP:
        return _BAIE_W
    if z >= _BAIE_APEX:
        return 0.0
    dz = z - _BAIE_IMP
    return max(0.0, sqrt(max(0.0, _ARC_R * _ARC_R - dz * dz)) - _ARC_C)


def _rayon_ogive(u0, z0, alpha):
    du, dz = cos(alpha), sin(alpha)
    lo, hi = 0.0, 0.85
    for _ in range(24):
        mid = 0.5 * (lo + hi)
        u = u0 + mid * du
        z = z0 + mid * dz
        if _BAIE_IMP <= z <= _BAIE_APEX and abs(u) <= _ogive_u(z):
            lo = mid
        else:
            hi = mid
    return u0 + lo * du, z0 + lo * dz


def _flamme_bougie(nom, base, rayon, h, m, phase):
    """Flamme dorée en goutte incurvée, en contact avec la mèche."""
    bx, by, bz = base
    pts = [base]
    sections = [[0]]
    n_seg, n_rings = 12, 8
    cp, sp = cos(phase), sin(phase)
    for j in range(1, n_rings + 1):
        t = j / (n_rings + 1.0)
        r = rayon * (t ** 0.42) * ((1.0 - t) ** 0.85) * 2.35
        lean = (t ** 1.7) * rayon * 0.82
        sway = 0.16 * rayon * sin(pi * t)
        ox = bx + lean * cp + sway * sp
        oy = by + lean * sp - sway * cp
        oz = bz + h * t
        debut = len(pts)
        for i in range(n_seg):
            a = tau * i / n_seg
            pts.append((ox + r * cos(a), oy + r * sin(a), oz))
        sections.append(range(debut, debut + n_seg))
    tip_lean = rayon * 0.88
    pts.append((bx + tip_lean * cp, by + tip_lean * sp, bz + h))
    sections.append([len(pts) - 1])
    faces = []
    for s0, s1 in zip(sections, sections[1:]):
        faces.extend(ruban(s0, s1))
    return objet(nom, pts, faces, m, True)


def _sol(m_bois):
    lot = _Lot(m_bois)
    n = 72
    rayons = [0.0, 1.35, 2.35, 3.35, 4.35]
    b = len(lot.p)
    lot.p.append((_SALLE_X, _SALLE_Y, _Z_SOL))
    prev = [b]
    for r in rayons[1:]:
        debut = len(lot.p)
        for i in range(n):
            a = tau * i / n
            lot.p.append((_SALLE_X + r * cos(a), _SALLE_Y + r * sin(a), _Z_SOL))
        cur = list(range(debut, debut + n))
        lot.f.extend(ruban(prev, cur))
        prev = cur
    lot.build("C_sol", doux=False)

    # Plinthe périphérique qui assure la jonction sous les tentures
    lot_p = _Lot(m_bois)
    th0, th1 = radians(-62.0), radians(226.0)
    steps = 80
    rows = []
    for i in range(steps + 1):
        th = th0 + (th1 - th0) * i / steps
        c, s = cos(th), sin(th)
        rows.append([
            (_SALLE_X + 3.18 * c, _SALLE_Y + 3.18 * s, _Z_SOL),
            (_SALLE_X + 3.18 * c, _SALLE_Y + 3.18 * s, _Z_SOL + 0.065),
            (_SALLE_X + 3.47 * c, _SALLE_Y + 3.47 * s, _Z_SOL + 0.065),
            (_SALLE_X + 3.47 * c, _SALLE_Y + 3.47 * s, _Z_SOL),
        ])
    lot_p.grid(rows, close_u=False, flip=True)
    lot_p.build("C_plinthe", doux=False)


def _petale_tapis(lot, cx, cy, z, r0, r1, a0, demi_l, n_st=5):
    """Pétale de lotus tissé dans le plan du tapis (3 et 4 sommets)."""
    b = len(lot.p)
    lot.p.append((cx + r0 * cos(a0), cy + r0 * sin(a0), z))
    for k in range(1, n_st):
        t = k / n_st
        r = r0 + (r1 - r0) * t
        w = demi_l * sin(pi * t) * (1.0 - 0.18 * t)
        da = w / max(r, 0.04)
        lot.p.append((cx + r * cos(a0 - da), cy + r * sin(a0 - da), z))
        lot.p.append((cx + r * cos(a0 + da), cy + r * sin(a0 + da), z))
    lot.p.append((cx + r1 * cos(a0), cy + r1 * sin(a0), z))
    lot.f.append((b, b + 1, b + 2))
    for k in range(n_st - 2):
        u = b + 1 + 2 * k
        lot.f.append((u, u + 2, u + 3, u + 1))
    u = b + 1 + 2 * (n_st - 2)
    lot.f.append((u, b + 1 + 2 * (n_st - 1), u + 1))


def _losange_tapis(lot, cx, cy, z, r, a, dr, da):
    p0 = (cx + (r - dr) * cos(a), cy + (r - dr) * sin(a), z)
    p1 = (cx + r * cos(a - da), cy + r * sin(a - da), z)
    p2 = (cx + (r + dr) * cos(a), cy + (r + dr) * sin(a), z)
    p3 = (cx + r * cos(a + da), cy + r * sin(a + da), z)
    lot.quad(p0, p1, p2, p3)


def _tapis_mandala(rng, m_rouge, m_paon, m_safran, m_cuivre):
    """Tapis mandala plat affleurant à z=0, couches espacées de 0.25 mm."""
    z0 = -0.00125  # champ rouge profond
    z1 = -0.00100  # bandes et grands pétales bleu paon
    z2 = -0.00075  # lobes, pétales intermédiaires et bordure cuivre
    z3 = -0.00050  # rosaces et pétales soie safran
    z4 = -0.00025  # filets fins safran / nervures
    z5 = 0.00000   # cœurs de rosaces et étoiles centrales

    lr = _Lot(m_rouge)
    lp = _Lot(m_paon)
    ls = _Lot(m_safran)
    lc = _Lot(m_cuivre)

    r_max = 2.02
    n_c = 96

    # Corps plat du tapis avec ourlet biseauté jusqu'au sol
    lr.disk(_CX, _CY, z0, r_max - 0.012, n=n_c)
    b = len(lr.p)
    for i in range(n_c):
        a = tau * i / n_c
        lr.p.append((_CX + (r_max - 0.012) * cos(a), _CY + (r_max - 0.012) * sin(a), z0))
    for i in range(n_c):
        a = tau * i / n_c
        lr.p.append((_CX + r_max * cos(a), _CY + r_max * sin(a), _Z_SOL))
    for i in range(n_c):
        j = (i + 1) % n_c
        lr.f.append((b + i, b + n_c + i, b + n_c + j, b + j))

    # Médaillon central à 12 lobes (r = 0..0.44)
    n_lob = 96
    b = len(lp.p)
    lp.p.append((_CX, _CY, z1))
    for i in range(n_lob):
        a = tau * i / n_lob
        rad = 0.405 + 0.032 * abs(sin(6.0 * a))
        lp.p.append((_CX + rad * cos(a), _CY + rad * sin(a), z1))
    for i in range(n_lob):
        j = (i + 1) % n_lob
        lp.f.append((b, b + 1 + i, b + 1 + j))

    for k in range(12):
        a = tau * k / 12.0
        _petale_tapis(lc, _CX, _CY, z2, 0.08, 0.37, a, 0.056, n_st=4)
        _petale_tapis(ls, _CX, _CY, z3, 0.05, 0.27, a + tau / 24.0, 0.040, n_st=4)
        _petale_tapis(lc, _CX, _CY, z4, 0.03, 0.16, a, 0.022, n_st=3)

    # Étoile centrale à 8 pointes
    b = len(ls.p)
    ls.p.append((_CX, _CY, z5))
    for i in range(16):
        a = tau * i / 16.0
        rad = 0.105 if i % 2 == 0 else 0.048
        ls.p.append((_CX + rad * cos(a), _CY + rad * sin(a), z5))
    for i in range(16):
        j = (i + 1) % 16
        ls.f.append((b, b + 1 + i, b + 1 + j))

    # Filets autour du médaillon
    ls.ring(_CX, _CY, z4, 0.438, 0.452, n=n_c)
    lc.ring(_CX, _CY, z2, 0.452, 0.468, n=n_c)

    # Couronne de 16 grands pétales de lotus (r = 0.47..1.03)
    for k in range(16):
        a = tau * k / 16.0
        _petale_tapis(lp, _CX, _CY, z1, 0.47, 0.99, a, 0.135, n_st=5)
        _petale_tapis(lc, _CX, _CY, z2, 0.51, 0.89, a, 0.088, n_st=5)
        _petale_tapis(ls, _CX, _CY, z3, 0.56, 0.78, a, 0.042, n_st=4)
        # Nervure fine safran
        ca, sa = cos(a), sin(a)
        nx, ny = -sa * 0.005, ca * 0.005
        ls.quad((_CX + 0.50 * ca - nx, _CY + 0.50 * sa - ny, z4),
                (_CX + 0.94 * ca - nx * 0.5, _CY + 0.94 * sa - ny * 0.5, z4),
                (_CX + 0.94 * ca + nx * 0.5, _CY + 0.94 * sa + ny * 0.5, z4),
                (_CX + 0.50 * ca + nx, _CY + 0.50 * sa + ny, z4))
        # Perle safran à la pointe du pétale
        ls.disk(_CX + 1.015 * ca, _CY + 1.015 * sa, z3, 0.020, n=10)
        # Bouton secondaire entre deux pétales
        a2 = a + tau / 32.0
        _petale_tapis(lc, _CX, _CY, z2, 0.47, 0.74, a2, 0.058, n_st=4)
        _petale_tapis(ls, _CX, _CY, z3, 0.52, 0.68, a2, 0.030, n_st=3)

    # Anneau bleu paon aux 24 lobes et rosaces (r = 1.045..1.49)
    lp.ring(_CX, _CY, z1, 1.045, 1.490, n=n_c)
    ls.ring(_CX, _CY, z4, 1.045, 1.062, n=n_c)
    ls.ring(_CX, _CY, z4, 1.080, 1.090, n=n_c)
    ls.ring(_CX, _CY, z4, 1.455, 1.466, n=n_c)
    ls.ring(_CX, _CY, z4, 1.482, 1.498, n=n_c)

    # Ruban sinusoïdal à 24 lobes en fil de cuivre
    n_wave = 144
    b = len(lc.p)
    for i in range(n_wave):
        a = tau * i / n_wave
        rm = 1.27 + 0.11 * sin(24.0 * a)
        lc.p.append((_CX + (rm - 0.022) * cos(a), _CY + (rm - 0.022) * sin(a), z2))
    for i in range(n_wave):
        a = tau * i / n_wave
        rm = 1.27 + 0.11 * sin(24.0 * a)
        lc.p.append((_CX + (rm + 0.022) * cos(a), _CY + (rm + 0.022) * sin(a), z2))
    for i in range(n_wave):
        j = (i + 1) % n_wave
        lc.f.append((b + i, b + n_wave + i, b + n_wave + j, b + j))

    # 24 rosaces safran & cuivre dans les creux des lobes
    for k in range(24):
        a = (k + 0.25) * tau / 24.0
        rx, ry = _CX + 1.27 * cos(a), _CY + 1.27 * sin(a)
        for j in range(6):
            aj = a + tau * j / 6.0
            _petale_tapis(ls, rx, ry, z3, 0.015, 0.088, aj, 0.022, n_st=3)
        lc.disk(rx, ry, z4, 0.024, n=10)
        ls.disk(rx, ry, z5, 0.011, n=8)
        # Filet radial entre rosaces
        ar = (k + 0.75) * tau / 24.0
        ca, sa = cos(ar), sin(ar)
        nx, ny = -sa * 0.0045, ca * 0.0045
        ls.quad((_CX + 1.10 * ca - nx, _CY + 1.10 * sa - ny, z4),
                (_CX + 1.44 * ca - nx, _CY + 1.44 * sa - ny, z4),
                (_CX + 1.44 * ca + nx, _CY + 1.44 * sa + ny, z4),
                (_CX + 1.10 * ca + nx, _CY + 1.10 * sa + ny, z4))

    # Grande bordure (r = 1.50..2.00) : cartouches en losanges et bande paon
    lp.ring(_CX, _CY, z1, 1.880, 1.985, n=n_c)
    ls.ring(_CX, _CY, z4, 1.872, 1.886, n=n_c)
    ls.ring(_CX, _CY, z4, 1.976, 1.994, n=n_c)
    lc.ring(_CX, _CY, z2, 1.994, 2.012, n=n_c)

    n_bord = 36
    for k in range(n_bord):
        a = tau * k / n_bord
        _losange_tapis(lc, _CX, _CY, z2, 1.688, a, 0.145, 0.070)
        _losange_tapis(ls, _CX, _CY, z3, 1.688, a, 0.095, 0.044)
        _losange_tapis(lp, _CX, _CY, z4, 1.688, a, 0.048, 0.022)
        ls.disk(_CX + 1.688 * cos(a), _CY + 1.688 * sin(a), z5, 0.012, n=8)
        # Demi-étoile d'entre-losange
        a2 = a + tau / (2.0 * n_bord)
        _losange_tapis(ls, _CX, _CY, z3, 1.555, a2, 0.042, 0.026)
        _losange_tapis(ls, _CX, _CY, z3, 1.820, a2, 0.042, 0.026)
        # Perles de bordure extérieure sur le bleu paon
        _losange_tapis(ls, _CX, _CY, z3, 1.932, a, 0.030, 0.020)
        _losange_tapis(lc, _CX, _CY, z2, 1.932, a2, 0.026, 0.018)

    # Franges de soie tout autour du tapis (reposant sur le parquet)
    n_fr = 160
    for k in range(n_fr):
        a = tau * k / n_fr
        da = rng.uniform(-0.008, 0.008)
        lon = rng.uniform(0.095, 0.125)
        w = 0.0055
        lot_f = ls if k % 3 != 0 else lc
        ca, sa = cos(a), sin(a)
        ca2, sa2 = cos(a + da), sin(a + da)
        nx, ny = -sa * w, ca * w
        nx2, ny2 = -sa2 * (w * 0.72), ca2 * (w * 0.72)
        r_s = r_max - 0.006
        r_m = r_s + lon * 0.45
        r_e = r_s + lon
        zm = _Z_SOL + 0.0010
        ze = _Z_SOL + 0.0003
        lot_f.quad(
            (_CX + r_s * ca - nx, _CY + r_s * sa - ny, z0),
            (_CX + r_m * ca2 - nx2, _CY + r_m * sa2 - ny2, zm),
            (_CX + r_m * ca2 + nx2, _CY + r_m * sa2 + ny2, zm),
            (_CX + r_s * ca + nx, _CY + r_s * sa + ny, z0),
        )
        lot_f.quad(
            (_CX + r_m * ca2 - nx2, _CY + r_m * sa2 - ny2, zm),
            (_CX + r_e * ca2 - nx2 * 0.7, _CY + r_e * sa2 - ny2 * 0.7, ze),
            (_CX + r_e * ca2 + nx2 * 0.7, _CY + r_e * sa2 + ny2 * 0.7, ze),
            (_CX + r_m * ca2 + nx2, _CY + r_m * sa2 + ny2, zm),
        )

    lr.build("C_tapis_rouge")
    lp.build("C_tapis_paon")
    ls.build("C_tapis_safran")
    lc.build("C_tapis_cuivre")


def _gland(nom, p, m_laiton, echelle=1.0):
    s = echelle
    profil = [
        (0.0, 0.0),
        (0.015 * s, 0.004 * s),
        (0.022 * s, 0.045 * s),
        (0.016 * s, 0.095 * s),
        (0.011 * s, 0.110 * s),
        (0.020 * s, 0.125 * s),
        (0.018 * s, 0.142 * s),
        (0.008 * s, 0.155 * s),
        (0.0, 0.162 * s),
    ]
    return tours(nom, (p[0], p[1], p[2] - 0.162 * s), profil, m_laiton, n=10)


def _tentures(m_vel, m_vel2, m_laiton):
    """Draperies circulaires de velours, cantonnière et retombées à embrasses."""
    # 1. Tenture circulaire principale en deux tronçons ouvrant sur la baie
    lot_m = _Lot(m_vel)
    z_top = 2.78
    nv = 14
    troncons = [
        (radians(-58.0), radians(126.8), 116),
        (radians(149.2), radians(222.0), 48),
    ]
    for th0, th1, nu in troncons:
        rows = []
        for i in range(nu + 1):
            th = th0 + (th1 - th0) * i / nu
            pli = (0.068 * sin(th * 30.0 + 0.4)
                   + 0.032 * sin(th * 57.0 - 1.1)
                   + 0.014 * sin(th * 13.0 + 2.0))
            row = []
            for j in range(nv + 1):
                tt = j / nv
                z = _Z_SOL + (z_top - _Z_SOL) * tt
                amp = 0.55 + 0.45 * (1.0 - tt)
                traine = 0.042 * ((1.0 - tt) ** 4.0)
                r = _R_MUR + pli * amp - traine
                row.append((_SALLE_X + r * cos(th), _SALLE_Y + r * sin(th), z))
            rows.append(row)
        lot_m.grid(rows, close_u=False, flip=True)
    lot_m.build("C_mur_velours", doux=True)

    # 2. Cantonnière festonnée continue et galon doré en haut du cercle
    lot_v = _Lot(m_vel2)
    th_a, th_b = radians(-58.0), radians(222.0)
    n_festons = 14
    nu_v = n_festons * 10
    rows_v = []
    galon_pts = []
    for i in range(nu_v + 1):
        u = i / nu_v
        th = th_a + (th_b - th_a) * u
        ph = (u * n_festons) % 1.0
        creux = sin(pi * ph)
        z_bas = 2.52 - 0.24 * (creux ** 0.85)
        r_pli = _R_MUR - 0.14 + 0.032 * sin(th * 42.0) - 0.035 * creux
        row = []
        for j in range(6):
            tt = j / 5.0
            z = z_bas + (z_top + 0.04 - z_bas) * tt
            r = r_pli + 0.03 * tt
            row.append((_SALLE_X + r * cos(th), _SALLE_Y + r * sin(th), z))
        rows_v.append(row)
        galon_pts.append((_SALLE_X + (r_pli - 0.008) * cos(th),
                          _SALLE_Y + (r_pli - 0.008) * sin(th), z_bas))
    lot_v.grid(rows_v, close_u=False, flip=True)
    lot_v.build("C_cantonniere", doux=True)
    trait("C_galon_cantonniere", galon_pts, 0.011, m_laiton, n=4, ferme=False)

    for k in range(1, n_festons):
        th = th_a + (th_b - th_a) * k / n_festons
        if radians(127.0) < th < radians(149.0):
            continue
        p_g = (_SALLE_X + (_R_MUR - 0.14) * cos(th),
               _SALLE_Y + (_R_MUR - 0.14) * sin(th), 2.52)
        _gland(f"C_gland_haut_{k}", p_g, m_laiton, echelle=0.95)

    # 3. Six retombées de rideaux à embrasses et galons dorés (courbes variées)
    # (nom, th_bord_haut, sens, largeur_rad, z_embrasse, tirage_rad, plis)
    rideaux_cfg = [
        ("baie_g", radians(148.6), +1.0, radians(15.0), 0.94, radians(6.8), 7),
        ("baie_d", radians(127.4), -1.0, radians(15.0), 0.98, radians(6.8), 7),
        ("fond_g", radians(96.0), +1.0, radians(13.5), 1.06, radians(5.2), 6),
        ("fond_d", radians(56.0), -1.0, radians(14.5), 0.90, radians(6.0), 6),
        ("cote_g", radians(176.0), +1.0, radians(13.0), 1.02, radians(5.0), 6),
        ("cote_d", radians(14.0), -1.0, radians(13.0), 0.96, radians(5.0), 6),
    ]
    lot_r = _Lot(m_vel2)
    for nom, th_in, sens, larg, z_emb, tir, n_plis in rideaux_cfg:
        nu_r, nv_r = 18, 16
        rows_r = []
        galon_bord = []
        emb_pts = []
        z_emb_i = 0
        best_dz = 9.0
        for j in range(nv_r + 1):
            z = _Z_SOL + (2.68 - _Z_SOL) * (j / nv_r)
            if abs(z - z_emb) < best_dz:
                best_dz = abs(z - z_emb)
                z_emb_i = j
        for i in range(nu_r + 1):
            s = i / nu_r  # 0 = bord libre côté galon, 1 = bord extérieur fixé
            row = []
            for j in range(nv_r + 1):
                tt = j / nv_r
                z = _Z_SOL + (2.68 - _Z_SOL) * tt
                # Courbe de pincement vers l'embrasse puis retombée souple au sol
                if z >= z_emb:
                    q = (z - z_emb) / (2.68 - z_emb)
                    pince = (1.0 - q) ** 1.45
                else:
                    q = (z_emb - z) / (z_emb - _Z_SOL)
                    pince = exp(-2.4 * q * q) * 0.72 + 0.28 * (1.0 - q)
                th_bord = th_in + sens * tir * pince
                th_ext = th_in + sens * larg
                # Resserrement des plis au niveau de l'embrasse
                th = th_bord + (th_ext - th_bord) * s
                amp = (0.048 - 0.022 * pince) * (0.45 + 0.55 * (1.0 - s))
                pli = amp * sin(s * pi * n_plis)
                avance = 0.145 + 0.055 * (1.0 - s) * (1.0 - 0.55 * pince)
                traine = 0.055 * ((1.0 - tt) ** 3.5)
                r = _R_MUR - avance - traine + pli
                pt = (_SALLE_X + r * cos(th), _SALLE_Y + r * sin(th), z)
                row.append(pt)
                if i == 0:
                    galon_bord.append((_SALLE_X + (r - 0.008) * cos(th),
                                       _SALLE_Y + (r - 0.008) * sin(th), z))
                if j == z_emb_i:
                    emb_pts.append((_SALLE_X + (r - 0.018) * cos(th),
                                    _SALLE_Y + (r - 0.018) * sin(th), z))
            rows_r.append(row)
        lot_r.grid(rows_r, close_u=False, flip=(sens > 0))
        trait(f"C_galon_{nom}", galon_bord, 0.0085, m_laiton, n=4, ferme=False)
        trait(f"C_embrasse_{nom}", emb_pts, 0.014, m_laiton, n=4, ferme=False)
        _gland(f"C_gland_{nom}", emb_pts[0], m_laiton, echelle=1.05)
    lot_r.build("C_rideaux", doux=True)


def _baie_gothique(m_bois, m_vel, m_laiton, m_nuit, m_bleu, m_turq):
    """Grande baie gothique à gauche, posée entre les tentures sans les traverser."""
    z_bas = _Z_SOL
    z_sill = _BAIE_SILL
    z_imp = _BAIE_IMP
    z_apex = _BAIE_APEX
    z_haut = 2.76
    w = _BAIE_W
    w_ext = 0.78

    # 1. Soubassement lambrissé et écoinçons qui ferment la baie entre les tentures
    lot_cadre = _Lot(m_bois)
    # Soubassement plein sous l'appui de fenêtre
    lot_cadre.quad(_baie_pt(-w_ext, 0.00, z_bas), _baie_pt(w_ext, 0.00, z_bas),
                   _baie_pt(w_ext, 0.00, z_sill), _baie_pt(-w_ext, 0.00, z_sill))
    # Tablette d'appui débordante
    lot_cadre.quad(_baie_pt(-0.64, -0.05, z_sill), _baie_pt(0.64, -0.05, z_sill),
                   _baie_pt(0.64, 0.08, z_sill), _baie_pt(-0.64, 0.08, z_sill))
    lot_cadre.quad(_baie_pt(-0.64, -0.05, z_sill - 0.035), _baie_pt(0.64, -0.05, z_sill - 0.035),
                   _baie_pt(0.64, -0.05, z_sill), _baie_pt(-0.64, -0.05, z_sill))
    # Jambages latéraux entre ouverture et tentures
    for sgn in (-1.0, 1.0):
        u0, u1 = (w, w_ext) if sgn > 0 else (-w_ext, -w)
        lot_cadre.quad(_baie_pt(u0, 0.00, z_sill), _baie_pt(u1, 0.00, z_sill),
                       _baie_pt(u1, 0.00, z_imp), _baie_pt(u0, 0.00, z_imp))
        # Ébrasure intérieure
        u_eb = sgn * w
        if sgn > 0:
            lot_cadre.quad(_baie_pt(u_eb, 0.00, z_sill), _baie_pt(u_eb, 0.08, z_sill),
                           _baie_pt(u_eb, 0.08, z_imp), _baie_pt(u_eb, 0.00, z_imp))
        else:
            lot_cadre.quad(_baie_pt(u_eb, 0.08, z_sill), _baie_pt(u_eb, 0.00, z_sill),
                           _baie_pt(u_eb, 0.00, z_imp), _baie_pt(u_eb, 0.08, z_imp))

    # Écoinçons au-dessus de l'ogive jusqu'au haut de la tenture (sans trou)
    n_arc = 18
    for sgn in (-1.0, 1.0):
        u_bord = sgn * w_ext
        for i in range(n_arc):
            t0 = i / n_arc
            t1 = (i + 1) / n_arc
            z0 = z_imp + (z_apex - z_imp) * t0
            z1 = z_imp + (z_apex - z_imp) * t1
            u0 = sgn * _ogive_u(z0)
            u1 = sgn * _ogive_u(z1)
            if sgn > 0:
                lot_cadre.quad(_baie_pt(u0, 0.00, z0), _baie_pt(u_bord, 0.00, z0),
                               _baie_pt(u_bord, 0.00, z1), _baie_pt(u1, 0.00, z1))
                lot_cadre.quad(_baie_pt(u0, 0.00, z0), _baie_pt(u0, 0.08, z0),
                               _baie_pt(u1, 0.08, z1), _baie_pt(u1, 0.00, z1))
            else:
                lot_cadre.quad(_baie_pt(u_bord, 0.00, z0), _baie_pt(u0, 0.00, z0),
                               _baie_pt(u1, 0.00, z1), _baie_pt(u_bord, 0.00, z1))
                lot_cadre.quad(_baie_pt(u0, 0.08, z0), _baie_pt(u0, 0.00, z0),
                               _baie_pt(u1, 0.00, z1), _baie_pt(u1, 0.08, z1))
    # Bandeau supérieur au-dessus de la pointe de l'ogive
    lot_cadre.quad(_baie_pt(-w_ext, 0.00, z_apex), _baie_pt(w_ext, 0.00, z_apex),
                   _baie_pt(w_ext, 0.00, z_haut), _baie_pt(-w_ext, 0.00, z_haut))
    lot_cadre.build("C_baie_cadre", doux=False)

    # Panneau de velours sombre sur le haut des écoinçons pour fondre le bois dans la pièce
    lot_eco = _Lot(m_vel)
    lot_eco.quad(_baie_pt(-w_ext, -0.005, z_apex + 0.08),
                 _baie_pt(w_ext, -0.005, z_apex + 0.08),
                 _baie_pt(w_ext, -0.005, z_haut),
                 _baie_pt(-w_ext, -0.005, z_haut))
    lot_eco.build("C_baie_fronton", doux=False)

    # Moulure d'ogive en bois sculpté encadrant le vitrail
    ogive_pts = [_baie_pt(-w, 0.005, z_sill)]
    for i in range(n_arc + 1):
        z = z_imp + (z_apex - z_imp) * i / n_arc
        ogive_pts.append(_baie_pt(-_ogive_u(z), 0.005, z))
    for i in range(1, n_arc + 1):
        z = z_apex - (z_apex - z_imp) * i / n_arc
        ogive_pts.append(_baie_pt(_ogive_u(z), 0.005, z))
    ogive_pts.append(_baie_pt(w, 0.005, z_sill))
    trait("C_baie_ogive", ogive_pts, 0.028, m_bois, n=6, ferme=True)

    # 2. Vitrail en mosaïque (nuances de bleu nuit, saphir et turquoise, classe 68)
    v_vit = 0.062
    ln = _Lot(m_nuit)
    lb = _Lot(m_bleu)
    lt = _Lot(m_turq)

    # Deux lancettes inférieures (z = 0.20..0.96) divisées en losanges plombés
    for side in (-1, 1):
        u_a = -w if side < 0 else 0.0
        u_b = 0.0 if side < 0 else w
        nx_g, nz_g = 4, 6
        for ix in range(nx_g):
            u0 = u_a + (u_b - u_a) * ix / nx_g
            u1 = u_a + (u_b - u_a) * (ix + 1) / nx_g
            um = 0.5 * (u0 + u1)
            for iz in range(nz_g):
                z0 = z_sill + (z_imp - z_sill) * iz / nz_g
                z1 = z_sill + (z_imp - z_sill) * (iz + 1) / nz_g
                zm = 0.5 * (z0 + z1)
                p00 = _baie_pt(u0, v_vit, z0)
                p10 = _baie_pt(u1, v_vit, z0)
                p11 = _baie_pt(u1, v_vit, z1)
                p01 = _baie_pt(u0, v_vit, z1)
                pm = _baie_pt(um, v_vit, zm)
                bord = (ix == 0 or ix == nx_g - 1 or iz == 0)
                centre_col = (ix in (1, 2))
                for idx_t, (pa, pb) in enumerate([(p00, p10), (p10, p11),
                                                  (p11, p01), (p01, p00)]):
                    if bord and ((ix == 0 and idx_t == 3) or (ix == nx_g - 1 and idx_t == 1)
                                 or (iz == 0 and idx_t == 0)):
                        lot_c = ln
                    elif centre_col and (iz in (2, 3, 4)) and (idx_t % 2 == (ix + iz) % 2):
                        lot_c = lt
                    elif (ix + iz + idx_t) % 3 == 0:
                        lot_c = ln
                    else:
                        lot_c = lb
                    lot_c.tri(pm, pa, pb)

    # Tympan en ogive (z = 0.96..1.58) : rosace centrale et rayons vers l'ogive
    u_ros, z_ros = 0.0, 1.20
    r_in, r_mid, r_ros = 0.095, 0.165, 0.210
    n_rad = 32
    centre_p = _baie_pt(u_ros, v_vit, z_ros)
    for k in range(n_rad):
        a0 = tau * k / n_rad
        a1 = tau * (k + 1) / n_rad
        p_i0 = _baie_pt(u_ros + r_in * cos(a0), v_vit, z_ros + r_in * sin(a0))
        p_i1 = _baie_pt(u_ros + r_in * cos(a1), v_vit, z_ros + r_in * sin(a1))
        p_m0 = _baie_pt(u_ros + r_mid * cos(a0), v_vit, z_ros + r_mid * sin(a0))
        p_m1 = _baie_pt(u_ros + r_mid * cos(a1), v_vit, z_ros + r_mid * sin(a1))
        p_r0 = _baie_pt(u_ros + r_ros * cos(a0), v_vit, z_ros + r_ros * sin(a0))
        p_r1 = _baie_pt(u_ros + r_ros * cos(a1), v_vit, z_ros + r_ros * sin(a1))
        # Cœur turquoise lumineux
        lt.tri(centre_p, p_i0, p_i1)
        # Couronne médiane alternée saphir / turquoise
        (lt if (k // 2) % 2 == 0 else lb).quad(p_i0, p_m0, p_m1, p_i1)
        # Anneau de rosace bleu nuit / saphir
        (ln if k % 2 == 0 else lb).quad(p_m0, p_r0, p_r1, p_m1)
        # Pont sans trou jusqu'au contour exact de l'ogive
        bo0 = _rayon_ogive(u_ros, z_ros, a0)
        bo1 = _rayon_ogive(u_ros, z_ros, a1)
        u_h0 = u_ros + r_ros * cos(a0)
        z_h0 = z_ros + r_ros * sin(a0)
        u_h1 = u_ros + r_ros * cos(a1)
        z_h1 = z_ros + r_ros * sin(a1)
        p_s0 = _baie_pt(0.45 * u_h0 + 0.55 * bo0[0], v_vit, 0.45 * z_h0 + 0.55 * bo0[1])
        p_s1 = _baie_pt(0.45 * u_h1 + 0.55 * bo1[0], v_vit, 0.45 * z_h1 + 0.55 * bo1[1])
        p_e0 = _baie_pt(bo0[0], v_vit, bo0[1])
        p_e1 = _baie_pt(bo1[0], v_vit, bo1[1])
        est_sommet = 6 <= k <= 9
        (lt if est_sommet else lb).quad(p_r0, p_s0, p_s1, p_r1)
        (lb if est_sommet else ln).quad(p_s0, p_e0, p_e1, p_s1)

    ln.build("C_vitrail_nuit", doux=False)
    lb.build("C_vitrail_bleu", doux=False)
    lt.build("C_vitrail_turq", doux=False)

    # 3. Arabesques dorées et remplage gothique en relief devant le vitrail
    v_or = 0.048
    # Meneau central et traverse d'imposte
    trait("C_baie_meneau", [_baie_pt(0.0, v_or, z_sill), _baie_pt(0.0, v_or, z_imp + 0.03)],
          0.014, m_laiton, n=4, ferme=False)
    trait("C_baie_imposte", [_baie_pt(-w, v_or, z_imp), _baie_pt(w, v_or, z_imp)],
          0.013, m_laiton, n=4, ferme=False)
    trait("C_baie_filet_ogive",
          [_baie_pt(p[0], v_or, p[1]) for p in
           [(-_ogive_u(z_imp + (z_apex - z_imp) * i / 14), z_imp + (z_apex - z_imp) * i / 14)
            for i in range(15)]
           + [(_ogive_u(z_apex - (z_apex - z_imp) * i / 14), z_apex - (z_apex - z_imp) * i / 14)
              for i in range(1, 15)]],
          0.010, m_laiton, n=4, ferme=False)

    # Cercles et 8 rayons de la rosace dorée
    for nom_r, rad, ep in [("rosace_ext", r_ros, 0.011),
                           ("rosace_mid", r_mid, 0.006),
                           ("rosace_int", r_in, 0.007)]:
        pts_c = [_baie_pt(u_ros + rad * cos(tau * i / 28), v_or, z_ros + rad * sin(tau * i / 28))
                 for i in range(28)]
        trait(f"C_baie_{nom_r}", pts_c, ep, m_laiton, n=6, ferme=True)

    for k in range(8):
        a = tau * k / 8.0
        trait(f"C_baie_rayon_{k}",
              [_baie_pt(u_ros + 0.025 * cos(a), v_or, z_ros + 0.025 * sin(a)),
               _baie_pt(u_ros + r_ros * cos(a), v_or, z_ros + r_ros * sin(a))],
              0.0055, m_laiton, n=4, ferme=False)
        # Lobes dorés festonnés dans la rosace
        a_mid = a + tau / 16.0
        arc_p = []
        for s in range(7):
            q = s / 6.0
            ang = a + (tau / 8.0) * q
            rr = r_mid + 0.036 * sin(pi * q)
            arc_p.append(_baie_pt(u_ros + rr * cos(ang), v_or, z_ros + rr * sin(ang)))
        trait(f"C_baie_lobe_{k}", arc_p, 0.005, m_laiton, n=4, ferme=False)

    # Arabesques en S et volutes dans les deux lancettes inférieures
    for idx, side in enumerate((-1.0, 1.0)):
        u_c = side * 0.28
        # Arc brisé miniature en haut de chaque lancette
        sub_arc = []
        for i in range(11):
            t = i / 10.0
            u = side * (0.04 + 0.48 * t)
            z = 0.78 + 0.16 * sin(pi * t) ** 0.75
            sub_arc.append(_baie_pt(u, v_or, z))
        trait(f"C_baie_subarc_{idx}", sub_arc, 0.008, m_laiton, n=4, ferme=False)

        # Grande tige arabesque sinueuse
        tige = []
        for i in range(17):
            t = i / 16.0
            z = z_sill + 0.04 + 0.68 * t
            u = u_c + side * 0.11 * sin(tau * t)
            tige.append(_baie_pt(u, v_or, z))
        trait(f"C_baie_arabesque_{idx}", tige, 0.0065, m_laiton, n=4, ferme=False)

        # Volutes latérales enroulées
        for kv, (zv, sv) in enumerate([(0.38, -1.0), (0.58, 1.0), (0.74, -1.0)]):
            vol = []
            for s in range(12):
                th = 0.55 * tau * s / 11.0
                rad = 0.095 * (1.0 - 0.62 * s / 11.0)
                u = u_c + sv * side * (0.08 + rad * cos(th))
                z = zv + rad * sin(th)
                vol.append(_baie_pt(u, v_or, z))
            trait(f"C_baie_volute_{idx}_{kv}", vol, 0.005, m_laiton, n=4, ferme=False)

    # Arabesques d'écoinçon et fleuron doré dans la pointe de l'ogive
    for idx, side in enumerate((-1.0, 1.0)):
        sc = []
        for i in range(11):
            t = i / 10.0
            u = side * (0.14 + 0.30 * t - 0.07 * sin(pi * t))
            z = 1.02 + 0.34 * (1.0 - t) * t * 2.5 + 0.12 * t
            sc.append(_baie_pt(u, v_or, z))
        trait(f"C_baie_tympan_{idx}", sc, 0.0055, m_laiton, n=4, ferme=False)
    fleur = [_baie_pt(0.06 * sin(tau * i / 10), v_or, 1.42 + 0.12 * i / 10) for i in range(11)]
    trait("C_baie_fleuron", fleur, 0.0055, m_laiton, n=4, ferme=False)


def _ajouter_bougie(idx, x, y, z0, cr, h, rng, lot_cire, m_laiton, m_meche, m_flamme):
    """Une bougie complète : bougeoir en laiton, cire, coulures en relief, flaque, mèche et flamme."""
    # 1. Petit bougeoir en laiton tourné, posé à plat sur z0
    r_pied = cr + 0.020
    r_col = cr + 0.010
    r_coup = cr + 0.028
    prof_b = [
        (0.0, 0.0),
        (r_pied, 0.0),
        (r_pied * 0.96, 0.005),
        (r_col, 0.009),
        (r_coup, 0.015),
        (r_coup, 0.021),
        (r_coup - 0.004, 0.022),
        (cr + 0.006, 0.012),
        (0.0, 0.010),
    ]
    tours(f"C_bougeoir_{idx}", (x, y, z0), prof_b, m_laiton, n=16)

    # 2. Flaque de cire fondue dans la coupelle du bougeoir
    z_c = z0 + 0.010
    ph_f = rng.uniform(0.0, tau)
    n_f = 14
    b = len(lot_cire.p)
    lot_cire.p.append((x, y, z_c + 0.009))
    s_prev = [b]
    for rk, zh in [(cr * 1.06, 0.0085), (cr + 0.014, 0.0060), (cr + 0.022, 0.0018)]:
        deb = len(lot_cire.p)
        for i in range(n_f):
            a = tau * i / n_f
            ond = 1.0 + 0.14 * sin(3.0 * a + ph_f) + 0.07 * cos(5.0 * a - ph_f)
            r = min(rk * ond, r_coup - 0.003)
            lot_cire.p.append((x + r * cos(a), y + r * sin(a), z_c + zh))
        cur = list(range(deb, deb + n_f))
        lot_cire.f.extend(ruban(s_prev, cur))
        s_prev = cur

    # 3. Fût de cire ivoire avec bord supérieur fondu irrégulier et cratère central
    n_c = 16
    ph_t = rng.uniform(0.0, tau)
    n_v = 5
    sections = []
    for j in range(n_v + 1):
        t = j / n_v
        deb = len(lot_cire.p)
        for i in range(n_c):
            a = tau * i / n_c
            dh = (0.0045 * sin(2.0 * a + ph_t) + 0.0025 * cos(3.0 * a - ph_t)) * (t * t)
            rr = cr * (1.0 - 0.04 * t + 0.02 * sin(pi * t))
            lot_cire.p.append((x + rr * cos(a), y + rr * sin(a), z_c + h * t + dh))
        sections.append(list(range(deb, deb + n_c)))
    # Rebord arrondi descendant dans le cratère de cire fondue
    deb = len(lot_cire.p)
    for i in range(n_c):
        a = tau * i / n_c
        dh = 0.003 * sin(2.0 * a + ph_t)
        lot_cire.p.append((x + cr * 0.72 * cos(a), y + cr * 0.72 * sin(a), z_c + h - 0.004 + dh))
    sections.append(list(range(deb, deb + n_c)))
    z_crat = z_c + h - 0.009
    lot_cire.p.append((x, y, z_crat))
    sections.append([len(lot_cire.p) - 1])
    for s0, s1 in zip(sections, sections[1:]):
        lot_cire.f.extend(ruban(s0, s1))

    # 4. Vraies coulures de cire en relief le long du fût
    nb_coul = rng.randint(3, 5)
    for kc in range(nb_coul):
        a_base = ph_t + tau * kc / nb_coul + rng.uniform(-0.25, 0.25)
        long_c = h * rng.uniform(0.28, 0.82)
        z_dep = z_c + h - 0.002 + 0.004 * sin(2.0 * a_base + ph_t)
        w_ang = rng.uniform(0.11, 0.17)
        prof_max = rng.uniform(0.0045, 0.0075)
        n_st = 6
        n_arc_c = 5
        rows_c = []
        for j in range(n_st + 1):
            t = j / n_st
            zz = z_dep - long_c * t
            a_c = a_base + 0.08 * sin(t * 4.5 + kc)
            # Renflement en goutte arrondie vers l'extrémité basse de la coulure
            goutte = 0.70 + 0.65 * exp(-((t - 0.84) / 0.16) ** 2)
            if t > 0.94:
                goutte *= (1.0 - t) / 0.06
            elif t < 0.08:
                goutte *= 0.4 + 0.6 * (t / 0.08)
            row = []
            for m_i in range(n_arc_c):
                u = (m_i / (n_arc_c - 1) - 0.5) * 2.0  # -1..1
                ang = a_c + u * w_ang * (0.65 + 0.35 * goutte)
                saillie = max(0.0, 1.0 - u * u) * prof_max * goutte
                rr = cr - 0.0012 + saillie
                row.append((x + rr * cos(ang), y + rr * sin(ang), zz))
            rows_c.append(row)
        lot_cire.grid(rows_c, close_u=False, flip=True)

    # 5. Mèche courbe en contact direct avec la flamme
    ang_m = rng.uniform(0.0, tau)
    h_m = rng.uniform(0.011, 0.015)
    p_m0 = (x, y, z_crat - 0.002)
    p_m1 = (x + 0.0025 * cos(ang_m), y + 0.0025 * sin(ang_m), z_crat + h_m * 0.6)
    p_m2 = (x + 0.0055 * cos(ang_m), y + 0.0055 * sin(ang_m), z_crat + h_m)
    tube(f"C_meche_{idx}_a", p_m0, p_m1, 0.0019, m_meche, fin=0.0017, n=5)
    tube(f"C_meche_{idx}_b", p_m1, p_m2, 0.0017, m_meche, fin=0.0014, n=5)

    # 6. Flamme dorée en goutte incurvée englobant le bout de la mèche
    f_r = rng.uniform(0.010, 0.014) * (0.85 + 0.3 * (cr / 0.032))
    f_h = rng.uniform(0.046, 0.064) * (0.85 + 0.25 * (cr / 0.032))
    f_base = (p_m2[0], p_m2[1], p_m2[2] - 0.0035)
    _flamme_bougie(f"C_flamme_{idx}", f_base, f_r, f_h, m_flamme, ang_m + rng.uniform(-0.5, 0.5))


def _bougies(rng, m_cire, m_laiton, m_meche, m_flamme):
    """Grand arc ouvert d'une vingtaine de bougies + deux grappes au premier plan."""
    lot_cire = _Lot(m_cire)
    configs = []

    # Grand arc ouvert vers le premier plan (21 bougies de diamètres et hauteurs variés)
    n_arc = 21
    for k in range(n_arc):
        th = radians(-20.0) + radians(220.0) * k / (n_arc - 1) + rng.uniform(-0.035, 0.035)
        rad = 1.54 + 0.08 * sin(k * 1.9) + rng.uniform(-0.04, 0.04)
        x = _CX + rad * cos(th)
        y = _CY + rad * sin(th)
        # Hauteurs plus basses devant la baie gothique pour préserver la vue du vitrail
        if radians(118.0) <= th <= radians(156.0):
            h = rng.uniform(0.11, 0.23)
        else:
            h = rng.uniform(0.12, 0.40) if k % 2 == 0 else rng.uniform(0.16, 0.32)
        cr = rng.uniform(0.023, 0.041)
        configs.append((x, y, _Z_TAPIS, cr, h))

    # Grappe premier plan gauche (près de la caméra, à gauche du sujet sans le cacher)
    grappe_g = [
        (-0.92, -0.96, 0.036, 0.25),
        (-0.74, -1.08, 0.030, 0.16),
        (-1.10, -0.80, 0.028, 0.30),
        (-0.84, -0.77, 0.034, 0.12),
    ]
    # Grappe premier plan droite (près de la caméra, à droite du sujet sans le cacher)
    grappe_d = [
        (0.95, -0.92, 0.035, 0.23),
        (1.15, -0.75, 0.032, 0.31),
        (0.80, -0.74, 0.033, 0.13),
        (1.17, -0.97, 0.028, 0.18),
    ]
    for x, y, cr, h in grappe_g + grappe_d:
        configs.append((x, y, _Z_TAPIS, cr, h))

    for idx, (x, y, z0, cr, h) in enumerate(configs):
        _ajouter_bougie(idx, x, y, z0, cr, h, rng, lot_cire, m_laiton, m_meche, m_flamme)

    lot_cire.build("C_cire_bougies", doux=True)


def _coussin_rond(nom, x, y, z0, rad, h, m_tissu, m_pass, m_brod):
    """Coussin de méditation rond capitonné avec passepoil et rosace brodée."""
    n = 28
    # Profil de révolution posé à plat sur z0 avec capiton haut et plis radiaux
    prof = [
        (0.00, 0.000),
        (0.45, 0.000),
        (0.82, 0.015),
        (0.97, 0.160),
        (1.00, 0.480),
        (0.96, 0.780),
        (0.80, 0.960),
        (0.48, 1.000),
        (0.18, 0.940),
        (0.00, 0.880),
    ]
    pts = []
    sections = []
    for k, (rf, zf) in enumerate(prof):
        if rf == 0.0:
            pts.append((x, y, z0 + h * zf))
            sections.append([len(pts) - 1])
        else:
            deb = len(pts)
            plis = 0.018 * sin(pi * zf)
            for i in range(n):
                a = tau * i / n
                r = rad * (rf + plis * cos(14.0 * a))
                pts.append((x + r * cos(a), y + r * sin(a), z0 + h * zf))
            sections.append(list(range(deb, deb + n)))
    faces = []
    for s0, s1 in zip(sections, sections[1:]):
        faces.extend(ruban(s0, s1))
    objet(nom, pts, faces, m_tissu, doux=True)

    # Passepoil circulaire sur l'équateur
    pass_pts = [(x + rad * 1.005 * cos(tau * i / n),
                 y + rad * 1.005 * sin(tau * i / n),
                 z0 + h * 0.48) for i in range(n)]
    trait(f"{nom}_passepoil", pass_pts, 0.0085, m_pass, n=6, ferme=True)

    # Bouton de capiton central
    ovale(f"{nom}_bouton", (x, y, z0 + h * 0.89), (0.026, 0.026, 0.013), m_pass, n=12, h=4)

    # Couronne brodée en relief léger sur le dessus
    brod_pts = [(x + rad * 0.56 * cos(tau * i / 24),
                 y + rad * 0.56 * sin(tau * i / 24),
                 z0 + h * 0.995) for i in range(24)]
    trait(f"{nom}_broderie", brod_pts, 0.005, m_brod, n=6, ferme=True)


def _coussin_brode(nom, x, y, z0, lx, ly, h, rot_z, m_tissu, m_pass, m_brod):
    """Coussin carré brodé souple avec passepoil continu et pompons aux coins."""
    nu, nv = 12, 12
    hx, hy = lx * 0.5, ly * 0.5

    def _dome(u, v):
        d = max(0.0, (1.0 - u * u) * (1.0 - v * v))
        return d ** 0.55

    def _pt(u, v, z_loc):
        rx, ry = _rot_xy(u * hx, v * hy, rot_z)
        return (x + rx, y + ry, z0 + z_loc)

    lot = _Lot(m_tissu)
    z_mid = h * 0.42
    top_rows, bot_rows = [], []
    for i in range(nu + 1):
        u = -1.0 + 2.0 * i / nu
        tr, br = [], []
        for j in range(nv + 1):
            v = -1.0 + 2.0 * j / nv
            dom = _dome(u, v)
            pli = 0.006 * dom * sin(pi * u * 2.0) * sin(pi * v * 2.0)
            z_t = z_mid + (h - z_mid) * dom + pli
            z_b = max(0.0, z_mid * (1.0 - dom * 1.18))
            tr.append(_pt(u, v, z_t))
            br.append(_pt(u, v, z_b))
        top_rows.append(tr)
        bot_rows.append(br)
    lot.grid(top_rows, close_u=False, flip=True)
    lot.grid(bot_rows, close_u=False, flip=False)
    lot.build(nom, doux=True)

    # Passepoil continu suivant le pourtour du coussin
    bord_uv = ([(u / 6.0, -1.0) for u in range(-6, 6)]
               + [(1.0, v / 6.0) for v in range(-6, 6)]
               + [(u / 6.0, 1.0) for u in range(6, -6, -1)]
               + [(-1.0, v / 6.0) for v in range(6, -6, -1)])
    pass_pts = [_pt(u * 1.01, v * 1.01, z_mid) for u, v in bord_uv]
    trait(f"{nom}_passepoil", pass_pts, 0.0085, m_pass, n=6, ferme=True)

    # Pompons aux quatre coins
    for kc, (su, sv) in enumerate([(-1.0, -1.0), (1.0, -1.0), (1.0, 1.0), (-1.0, 1.0)]):
        pc = _pt(su * 1.04, sv * 1.04, z_mid - 0.008)
        ovale(f"{nom}_pompon_{kc}", pc, (0.022, 0.022, 0.018), m_pass, n=8, h=4)

    # Motif losange brodé épousant le galbe supérieur du coussin
    cadre_b = [(-0.55, 0.0), (0.0, -0.55), (0.55, 0.0), (0.0, 0.55)]
    brod_pts = []
    for k in range(4):
        u0, v0 = cadre_b[k]
        u1, v1 = cadre_b[(k + 1) % 4]
        for s in range(4):
            t = s / 4.0
            u, v = u0 + (u1 - u0) * t, v0 + (v1 - v0) * t
            dom = _dome(u, v)
            z_t = z_mid + (h - z_mid) * dom + 0.004
            brod_pts.append(_pt(u, v, z_t))
    trait(f"{nom}_broderie", brod_pts, 0.0055, m_brod, n=6, ferme=True)


def _coussins(m_rouge, m_paon, m_safran, m_cuivre):
    # Coussins posés proprement autour de l'arc de bougies sans gêner le sujet
    _coussin_rond("C_coussin_g_av", -2.22, -0.08, _Z_SOL, 0.30, 0.14, m_paon, m_safran, m_cuivre)
    _coussin_brode("C_coussin_g_mid", -2.22, 1.24, _Z_SOL, 0.62, 0.56, 0.17,
                   radians(24.0), m_rouge, m_safran, m_cuivre)
    _coussin_rond("C_coussin_fond_g", -1.46, 2.26, _Z_SOL, 0.31, 0.15, m_cuivre, m_safran, m_rouge)
    _coussin_brode("C_coussin_fond_d", 0.92, 2.48, _Z_SOL, 0.66, 0.58, 0.18,
                   radians(-18.0), m_paon, m_safran, m_cuivre)
    # Petit coussin rond posé sur le coussin brodé du fond droit
    _coussin_rond("C_coussin_fond_d2", 0.96, 2.50, _Z_SOL + 0.155, 0.24, 0.11, m_rouge, m_safran, m_paon)
    _coussin_brode("C_coussin_d_fond", 1.82, 1.88, _Z_SOL, 0.62, 0.54, 0.16,
                   radians(-48.0), m_rouge, m_safran, m_cuivre)
    _coussin_rond("C_coussin_d_cote", 2.08, 0.72, _Z_SOL, 0.31, 0.15, m_cuivre, m_safran, m_paon)


def _bol_et_accessoires(rng, m_bronze, m_bois, m_rouge, m_encens, m_q1, m_q2, m_petale):
    """Bol chantant creux, maillet au tapis, encens, coupelles, quartz anguleux et pétales."""
    # 1. Bol chantant en bronze véritablement creux, posé sur le tapis
    bx, by = 0.76, 0.42
    prof_bol = [
        (0.000, 0.000),
        (0.068, 0.000),
        (0.090, 0.010),
        (0.114, 0.036),
        (0.124, 0.068),
        (0.121, 0.098),
        (0.118, 0.109),
        (0.114, 0.113),
        (0.110, 0.108),
        (0.112, 0.094),
        (0.114, 0.066),
        (0.103, 0.036),
        (0.078, 0.016),
        (0.000, 0.011),
    ]
    tours("C_bol_chantant", (bx, by, _Z_TAPIS), prof_bol, m_bronze, n=36)

    # Maillet posé à plat sur le tapis juste à côté du bol (z ajusté aux rayons)
    p_tete = (0.94, 0.28, _Z_TAPIS + 0.022)
    p_queue = (1.10, 0.46, _Z_TAPIS + 0.011)
    dx, dy, dz = p_queue[0] - p_tete[0], p_queue[1] - p_tete[1], p_queue[2] - p_tete[2]
    p_junc = (p_tete[0] + dx * 0.32, p_tete[1] + dy * 0.32, p_tete[2] + dz * 0.32)
    tube("C_maillet_tete", p_tete, p_junc, 0.022, m_rouge, fin=0.021, n=14)
    tube("C_maillet_manche", p_junc, p_queue, 0.013, m_bois, fin=0.011, n=12)

    # 2. Porte-encens barque en bronze creusé + bâtons d'encens inclinés
    ex, ey = -0.82, 0.36
    rot_e = radians(32.0)
    lot_enc = _Lot(m_bronze)
    nu_e = 14
    rows_e = []
    for i in range(nu_e + 1):
        t = i / nu_e  # 0 = socle percé, 1 = pointe de la barque
        lx = -0.11 + 0.23 * t
        demi_l = 0.028 * sin(pi * (0.14 + 0.84 * t))
        z_bord = 0.018 + 0.012 * ((1.0 - t) ** 2) + 0.010 * (t ** 3)
        z_fond = 0.006 + 0.006 * (t ** 2)
        prof_e = [
            (-demi_l, z_bord),
            (-demi_l * 0.72, z_fond),
            (0.0, z_fond - 0.002),
            (demi_l * 0.72, z_fond),
            (demi_l, z_bord),
            (demi_l * 0.82, 0.0),
            (-demi_l * 0.82, 0.0),
            (-demi_l, z_bord),
        ]
        row = []
        for ly, lz in prof_e:
            wx, wy = _rot_xy(lx, ly, rot_e)
            row.append((ex + wx, ey + wy, _Z_TAPIS + lz))
        rows_e.append(row)
    lot_enc.grid(rows_e, close_u=False, flip=True)
    lot_enc.build("C_porte_encens", doux=True)

    # Socle cylindrique d'insertion + 2 bâtons d'encens bien engagés dans le support
    sx, sy = _rot_xy(-0.092, 0.0, rot_e)
    tours("C_porte_encens_socle", (ex + sx, ey + sy, _Z_TAPIS),
          [(0.0, 0.0), (0.018, 0.0), (0.015, 0.022), (0.010, 0.028), (0.0, 0.028)],
          m_bronze, n=14)
    for kb, (off_y, incl, lon) in enumerate([(-0.003, 0.44, 0.21), (0.004, 0.56, 0.19)]):
        p0x, p0y = _rot_xy(-0.092, off_y, rot_e)
        p1x, p1y = _rot_xy(-0.092 + lon * cos(incl), off_y + 0.012 * (kb - 0.5), rot_e)
        tube(f"C_encens_{kb}",
             (ex + p0x, ey + p0y, _Z_TAPIS + 0.020),
             (ex + p1x, ey + p1y, _Z_TAPIS + 0.020 + lon * sin(incl)),
             0.0022, m_encens, fin=0.0018, n=5)

    # Deux petites coupelles d'offrande creuses en bronze
    prof_coup = [
        (0.0, 0.0), (0.052, 0.0), (0.078, 0.016), (0.084, 0.036),
        (0.080, 0.040), (0.074, 0.035), (0.068, 0.018), (0.045, 0.007), (0.0, 0.006),
    ]
    for kc, (cx, cy) in enumerate([(-1.08, 1.38), (1.06, 1.36)]):
        tours(f"C_coupelle_{kc}", (cx, cy, _Z_TAPIS), prof_coup, m_bronze, n=22)

    # 3. Cristaux de quartz anguleux (prismes hexagonaux à pointe pyramidale facettée)
    def _prisme_quartz(lot, base, r, h, tilt_x, tilt_y, rot_z):
        h_corps = h * 0.68
        h_tip = h
        cx_t, sx_t = cos(tilt_x), sin(tilt_x)
        cy_t, sy_t = cos(tilt_y), sin(tilt_y)
        cz_t, sz_t = cos(rot_z), sin(rot_z)

        def _xf(px, py, pz):
            # Rotation X puis Y puis Z
            y1 = py * cx_t - pz * sx_t
            z1 = py * sx_t + pz * cx_t
            x2 = px * cy_t + z1 * sy_t
            z2 = -px * sy_t + z1 * cy_t
            x3 = x2 * cz_t - y1 * sz_t
            y3 = x2 * sz_t + y1 * cz_t
            return (base[0] + x3, base[1] + y3, base[2] + z2)

        b = len(lot.p)
        lot.p.append(_xf(0.0, 0.0, 0.0))
        for i in range(6):
            a = tau * i / 6.0
            lot.p.append(_xf(r * cos(a), r * sin(a), 0.0))
        for i in range(6):
            a = tau * i / 6.0
            asym = 1.0 + 0.06 * sin(2.0 * a + 0.5)
            lot.p.append(_xf(r * 0.96 * cos(a), r * 0.96 * sin(a), h_corps * asym))
        lot.p.append(_xf(0.002 * r, -0.001 * r, h_tip))
        for i in range(6):
            j = (i + 1) % 6
            lot.f.append((b, b + 1 + j, b + 1 + i))
            lot.f.append((b + 1 + i, b + 1 + j, b + 7 + j, b + 7 + i))
            lot.f.append((b + 7 + i, b + 7 + j, b + 13))

    lot_q1 = _Lot(m_q1)
    lot_q2 = _Lot(m_q2)
    amas = [
        (lot_q1, 1.12, 0.84, [
            (0.00, 0.00, 0.028, 0.135, 0.08, -0.05, 0.2),
            (0.032, 0.018, 0.022, 0.105, 0.28, 0.22, 1.1),
            (-0.028, 0.022, 0.020, 0.095, -0.26, 0.24, 2.3),
            (0.012, -0.032, 0.019, 0.082, 0.34, -0.18, 3.8),
            (-0.036, -0.018, 0.016, 0.072, -0.35, -0.26, 5.0),
            (0.048, -0.012, 0.014, 0.062, 0.48, 0.10, 0.9),
        ]),
        (lot_q2, -1.10, 0.82, [
            (0.00, 0.00, 0.026, 0.125, -0.06, 0.07, 0.8),
            (-0.030, 0.016, 0.021, 0.098, -0.30, -0.20, 1.9),
            (0.028, 0.020, 0.019, 0.088, 0.26, -0.22, 3.1),
            (-0.010, -0.030, 0.018, 0.076, -0.32, 0.24, 4.4),
            (0.034, -0.016, 0.015, 0.066, 0.42, 0.18, 5.6),
        ]),
    ]
    for lot_q, qx, qy, specs in amas:
        for ox, oy, rad, h, tx, ty, rz in specs:
            # Base légèrement ancrée à z=0 pour éliminer tout flottement malgré l'inclinaison
            _prisme_quartz(lot_q, (qx + ox, qy + oy, _Z_TAPIS - 0.004), rad, h, tx, ty, rz)
    lot_q1.build("C_quartz_clair", doux=False)
    lot_q2.build("C_quartz_ambre", doux=False)

    # 4. Pétales délicatement incurvés parsemés sur le tapis (hors empreinte du sujet)
    lot_p = _Lot(m_petale)
    nb_ok = 0
    for _ in range(220):
        if nb_ok >= 108:
            break
        ang = rng.uniform(0.0, tau)
        rad = sqrt(rng.uniform(0.18, 1.0)) * 1.82
        px = _CX + rad * cos(ang)
        py = _CY + rad * sin(ang)
        if -0.42 <= px <= 0.42 and -1.12 <= py <= 0.26:
            continue
        ori = rng.uniform(0.0, tau)
        lon = rng.uniform(0.024, 0.042)
        lar = lon * rng.uniform(0.58, 0.78)
        ca, sa = cos(ori), sin(ori)
        nx, ny = -sa, ca
        z_b = _Z_TAPIS + 0.0006
        z_m = _Z_TAPIS + 0.0022
        z_e = _Z_TAPIS + rng.uniform(0.0035, 0.0065)
        p0 = (px - lon * 0.45 * ca, py - lon * 0.45 * sa, z_b)
        p1 = (px - lar * 0.5 * nx, py - lar * 0.5 * ny, z_m)
        p2 = (px + lon * 0.12 * ca, py + lon * 0.12 * sa, z_b + 0.0005)
        p3 = (px + lar * 0.5 * nx, py + lar * 0.5 * ny, z_m)
        p4 = (px + lon * 0.55 * ca, py + lon * 0.55 * sa, z_e)
        lot_p.tri(p0, p1, p2)
        lot_p.tri(p0, p2, p3)
        lot_p.tri(p2, p1, p4)
        lot_p.tri(p2, p4, p3)
        nb_ok += 1
    lot_p.build("C_petales", doux=True)


def _gong(bois, bronze, laiton, soie):
    """Un gong repoussé suspendu dans le pan de velours en face du vitrail."""
    cx, cy, cz = .42, 3.04, .97
    axe = (pi/2, 0., 0.)
    profil = [(0., -.012), (.35, -.032), (.37, -.070), (.38, -.067),
              (.378, -.012), (.366, .002), (.334, .004), (.326, .016),
              (.316, .017), (.309, .004), (.201, .011), (.145, .029),
              (.129, .029), (.117, .025), (.096, .035), (.074, .070),
              (.046, .086), (0., .093)]
    tours("Gong", (cx, cy, cz), profil, bronze, n=64, rot=axe)
    for r, d in [(.354, .004), (.321, .017), (.136, .028)]:
        cercle = [(cx + r*cos(i*tau/64), cy-d, cz + r*sin(i*tau/64)) for i in range(64)]
        trait("Cercle de laiton", cercle, .0045, laiton, n=5, ferme=True)
    for i in range(12):
        petale = []
        for j in range(24):
            a = j*tau/24
            r = .222 + .068*cos(a)
            th = tau*i/12 + .14*sin(a)
            relief = .023 - .12*(r-.154) + .009*max(0., (.20-r)/.046)
            petale.append((cx + r*cos(th), cy-relief, cz + r*sin(th)))
        trait("Lotus ciselé", petale, .0045, laiton, n=5, ferme=True)
    for s in (-1., 1.):
        x = cx + s*.475
        tube("Pied", (x, cy-.172, .022), (x, cy+.172, .022), .025, bois)
        tube("Montant", (x, cy, .022), (x, cy, 1.557), .027, bois)
        for h in (.06, .26, 1.375, 1.5):
            tube("Bague", (x, cy, h), (x, cy, h+.023), .031, laiton)
        ovale("Fleuron", (x, cy, 1.57), (.04,.04,.055), laiton)
        trait("Cordon tressé", [(cx+s*.195, cy-.002, cz+.312),
                                 (cx+s*.249, cy-.026, 1.454),
                                 (cx+s*.25, cy, 1.495),
                                 (cx+s*.25, cy+.03, 1.462),
                                 (cx+s*.195, cy+.036, cz+.312)], .008, soie, n=6)
    tube("Traverse", (cx-.564,cy,1.46), (cx+.564,cy,1.46), .033, bois)


def cercle():
    rng = Random(9090)

    # Matières (classe 65 bronze, 68 vitraux, 61 flammes, 0 pour tout le reste)
    m_bois = mat("C_bois", "3a2318", rug=0.72, bruit=10, grain=0.002, autre="24150e")
    m_velours = mat("C_velours", "4e1936", rug=0.92, bruit=12, grain=0.003, autre="2d0d1f")
    m_velours2 = mat("C_velours2", "65203d", rug=0.90, bruit=14, grain=0.003, autre="3a1023")
    m_tapis_rouge = mat("C_tapis_rouge", "751a27", rug=0.68, bruit=24, grain=0.0015, autre="4e0f19")
    m_tapis_paon = mat("C_tapis_paon", "145868", rug=0.64, bruit=24, grain=0.0015, autre="0c3844")
    m_tapis_safran = mat("C_tapis_safran", "da9b27", rug=0.46, metal=0.16, bruit=26, grain=0.001, autre="ac7215")
    m_tapis_cuivre = mat("C_tapis_cuivre", "b45529", rug=0.48, metal=0.25, bruit=24, grain=0.001, autre="823818")
    m_laiton = mat("C_laiton", "d4a846", rug=0.28, metal=0.88, bruit=16, autre="9e7828")
    m_bronze = mat("C_bronze", "a67434", rug=0.26, metal=0.90, bruit=18, grain=0.001, autre="754e20", classe=65)
    m_cire = mat("C_cire", "f2e8cf", rug=0.48, bruit=12, grain=0.0008, autre="ded0ae")
    m_meche = mat("C_meche", "241b14", rug=0.95)
    m_flamme = mat("C_flamme", "ffc259", rug=1.0, lueur=7.0, jour=0.0, classe=61)
    m_vitrail_nuit = mat("C_vitrail_nuit", "18387a", rug=0.22, bruit=12, autre="0e2454", lueur=0.55, jour=1.4, classe=68)
    m_vitrail_bleu = mat("C_vitrail_bleu", "2868b8", rug=0.20, bruit=10, autre="1a4b8c", lueur=0.90, jour=1.9, classe=68)
    m_vitrail_turq = mat("C_vitrail_turq", "2caab5", rug=0.18, bruit=10, autre="1c7e8a", lueur=1.20, jour=2.3, classe=68)
    m_petale = mat("C_petale", "d46078", rug=0.78, bruit=16, autre="993048")
    m_quartz = mat("C_quartz", "bdd9e6", rug=0.12, metal=0.05, bruit=14, autre="8cb4c8")
    m_quartz_ambre = mat("C_quartz_ambre", "d6b06c", rug=0.15, metal=0.05, bruit=14, autre="a68142")
    m_encens = mat("C_encens", "5c3e26", rug=0.92)

    _sol(m_bois)
    _tapis_mandala(rng, m_tapis_rouge, m_tapis_paon, m_tapis_safran, m_tapis_cuivre)
    _tentures(m_velours, m_velours2, m_laiton)
    _baie_gothique(m_bois, m_velours, m_laiton, m_vitrail_nuit, m_vitrail_bleu, m_vitrail_turq)
    _bougies(rng, m_cire, m_laiton, m_meche, m_flamme)
    _coussins(m_tapis_rouge, m_tapis_paon, m_tapis_safran, m_tapis_cuivre)
    _gong(m_bois, m_bronze, m_laiton, m_tapis_safran)
    _bol_et_accessoires(rng, m_bronze, m_bois, m_tapis_rouge, m_encens, m_quartz, m_quartz_ambre, m_petale)


def eclairage(jour):
    """Lumières propres à la pièce (distinctes nuit / jour, sans dupliquer celles du sujet)."""
    source("L_reflet_gong", (.97, 1.88, 1.55), "ffedba" if jour else "ffa862",
           20 if jour else 14, taille=.85, vers=(.32,3.,1.))
    if jour:
        source("L_cercle_soleil", (-2.20, 2.24, 1.28), "ffd38a", 260, taille=0.55, vers=(0.45, -0.15, 0.05))
        source("L_cercle_ciel", (-2.10, 2.15, 1.05), "9ecfff", 85, taille=1.15, vers=(0.30, 0.30, 0.65))
        source("L_cercle_rebond", (0.35, 0.25, 0.35), "ffdfb0", 48, taille=1.50, vers=(0.40, 2.60, 1.40))
        source("L_cercle_velours_g", (-1.35, 0.25, 1.85), "d4dff5", 42, taille=1.40, vers=(-3.10, -0.20, 0.90))
        source("L_cercle_plafond", (0.15, 0.65, 2.35), "f2eee6", 55, taille=2.00, vers=(0.00, 0.40, 0.00))
    else:
        source("L_cercle_bougies_fond", (0.00, 1.85, 0.42), "ff9f43", 26, taille=0.35)
        source("L_cercle_bougies_g", (-1.35, 1.05, 0.38), "ff9a3c", 22, taille=0.30)
        source("L_cercle_bougies_d", (1.35, 0.95, 0.38), "ff9e42", 24, taille=0.30)
        source("L_cercle_grappe_g", (-0.92, -0.88, 0.30), "ffa248", 14, taille=0.22)
        source("L_cercle_grappe_d", (1.05, -0.80, 0.30), "ffa248", 14, taille=0.22)
        source("L_cercle_baie_nuit", (-2.18, 2.22, 1.05), "4f96ff", 65, taille=0.85, vers=(0.25, 0.15, 0.20))
        source("L_cercle_baie_halo", (-2.35, 2.38, 1.32), "48c8d8", 18, taille=0.55, vers=(-1.10, 1.00, 0.90))
        source("L_cercle_velours_fond", (0.35, 1.65, 1.85), "b56b4e", 36, taille=1.40, vers=(0.40, 3.20, 1.10))
        source("L_cercle_velours_g", (-1.45, 0.35, 1.65), "5a73a8", 28, taille=1.30, vers=(-3.20, -0.10, 0.90))
        source("L_cercle_velours_d", (1.25, 0.15, 1.65), "b87654", 24, taille=1.20, vers=(3.10, 0.20, 0.90))
        source("L_cercle_voute_nuit", (0.00, 0.55, 2.25), "6e6a8a", 22, taille=1.80, vers=(0.00, 0.55, 0.00))
