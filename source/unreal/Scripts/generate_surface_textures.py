#!/usr/bin/env python3
"""Generate deterministic, seamless, original Ricochey PBR surface maps."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path

import numpy as np
from PIL import Image


STYLES = (
    "riveted_steel",
    "brushed_steel",
    "rusted_steel",
    "oak_planks",
    "walnut_planks",
    "bamboo_slats",
    "stained_glass",
    "mosaic_glass",
    "neon_liquid",
    "glazed_brick",
    "led_tiles",
    "gold_foil",
    "molten_gold",
    "gold_plaster",
    "chrome_panels",
    "ceramic_pearl",
    "wet_concrete",
    "copper_patina",
    "carbon_fiber",
    "obsidian_mirror",
)


def periodic_noise(x, y, seed, octaves=6):
    rng = np.random.default_rng(seed)
    result = np.zeros_like(x, dtype=np.float32)
    weight_sum = 0.0
    for octave in range(octaves):
        frequency = 1 << octave
        weight = 0.55**octave
        for _ in range(3):
            kx = int(rng.integers(1, 4)) * frequency
            ky = int(rng.integers(0, 4)) * frequency
            phase = float(rng.random() * np.pi * 2.0)
            result += np.sin(x * kx + y * ky + phase) * weight
            weight_sum += weight
    result /= max(weight_sum, 1e-6)
    return np.clip(result * 0.5 + 0.5, 0.0, 1.0)


def cell_values(size, cells, seed):
    rng = np.random.default_rng(seed)
    palette = rng.random((cells, cells), dtype=np.float32)
    yy, xx = np.mgrid[0:size, 0:size]
    return palette[(yy * cells // size) % cells, (xx * cells // size) % cells]


def rgb(color, size):
    value = np.asarray(color, dtype=np.float32)
    return np.broadcast_to(value, (size, size, 3)).copy()


def blend(a, b, mask):
    if mask.ndim == 2:
        mask = mask[..., None]
    return a * (1.0 - mask) + b * mask


def grid_lines(u, v, cells_x, cells_y, width=0.035, offset_rows=False):
    row = np.floor(v * cells_y)
    shifted_u = u + (0.5 / cells_x) * ((row.astype(np.int32) & 1) if offset_rows else 0)
    fu = np.mod(shifted_u * cells_x, 1.0)
    fv = np.mod(v * cells_y, 1.0)
    return np.maximum(np.exp(-np.minimum(fu, 1.0 - fu) ** 2 / width**2),
                      np.exp(-np.minimum(fv, 1.0 - fv) ** 2 / width**2))


def smoothstep(edge0, edge1, value):
    t = np.clip((value - edge0) / max(edge1 - edge0, 1e-6), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def stripe_noise(u, seed, octaves=4):
    """Bruit periodique 1D le long de u (colonnes coherentes verticalement)."""
    rng = np.random.default_rng(seed)
    result = np.zeros_like(u, dtype=np.float32)
    weight_sum = 0.0
    for octave in range(octaves):
        frequency = 1 << octave
        weight = 0.6**octave
        for _ in range(3):
            k = int(rng.integers(1, 5)) * frequency
            phase = float(rng.random() * np.pi * 2.0)
            result += np.sin(u * np.pi * 2.0 * k + phase) * weight
            weight_sum += weight
    result /= max(weight_sum, 1e-6)
    return np.clip(result * 0.5 + 0.5, 0.0, 1.0)


def hash01(index, seed):
    """Valeur pseudo-aleatoire deterministe en [0,1) par indice entier."""
    mixed = (index.astype(np.int64) * 2654435761 + int(seed)) & 0x7FFFFFFF
    mixed = ((mixed ^ (mixed >> 15)) * 2246822519) & 0x7FFFFFFF
    return ((mixed ^ (mixed >> 13)) % 65536).astype(np.float32) / 65536.0


def tri_wave(t):
    """Onde triangulaire periodique en [0,1] (aretes nettes)."""
    return np.abs(np.mod(t, 1.0) * 2.0 - 1.0).astype(np.float32)


def normal_from_height(height, strength):
    dx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * strength
    dy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * strength
    normal = np.stack((-dx, -dy, np.ones_like(height)), axis=-1)
    normal /= np.maximum(np.linalg.norm(normal, axis=-1, keepdims=True), 1e-6)
    return normal * 0.5 + 0.5


def style_maps(token, size):
    yy, xx = np.mgrid[0:size, 0:size]
    u = xx.astype(np.float32) / size
    v = yy.astype(np.float32) / size
    x = u * np.pi * 2.0
    y = v * np.pi * 2.0
    seed = int(hashlib.sha256(token.encode()).hexdigest()[:8], 16)
    n1 = periodic_noise(x, y, seed)
    n2 = periodic_noise(x, y, seed ^ 0xA53C9E21, 4)
    fine = periodic_noise(x, y, seed ^ 0x7F4A7C15, 8)
    base = rgb((0.4, 0.4, 0.4), size)
    height = (n1 - 0.5) * 0.08
    rough = np.full((size, size), 0.45, dtype=np.float32)
    metal = np.zeros((size, size), dtype=np.float32)
    emissive = np.zeros((size, size), dtype=np.float32)
    normal_strength = 2.5

    if token == "riveted_steel":
        seams = grid_lines(u, v, 4, 5, 0.018)
        cu = np.mod(u * 8.0, 1.0) - 0.5
        cv = np.mod(v * 10.0, 1.0) - 0.5
        rivets = np.exp(-((cu * cu + cv * cv) / 0.010) ** 2)
        shade = 0.58 + (n1 - 0.5) * 0.16 + (fine - 0.5) * 0.08
        base = rgb((0.72, 0.76, 0.82), size) * shade[..., None]
        base *= (1.0 - seams[..., None] * 0.42)
        base += rivets[..., None] * 0.18
        height = rivets * 0.22 - seams * 0.12 + (fine - 0.5) * 0.035
        rough = np.clip(0.31 + fine * 0.20 + seams * 0.20, 0, 1)
        metal[:] = 1.0
        normal_strength = 5.5
    elif token == "brushed_steel":
        strokes = np.sin(y * 96.0 + np.sin(x * 3.0) * 1.4) * 0.5 + 0.5
        shade = 0.66 + (strokes - 0.5) * 0.14 + (n1 - 0.5) * 0.08
        base = rgb((0.76, 0.80, 0.86), size) * shade[..., None]
        height = (strokes - 0.5) * 0.025 + (fine - 0.5) * 0.012
        rough = np.clip(0.19 + strokes * 0.12, 0, 1)
        metal[:] = 1.0
    elif token == "rusted_steel":
        # Panneaux soudes : la rouille part des joints et coule verticalement,
        # la croute s'ecaille par cellules (bords nets) sur l'acier nu.
        panels_x, panels_y = 3, 3
        pu = np.mod(u * panels_x, 1.0)
        pv = np.mod(v * panels_y, 1.0)
        edge = np.minimum(np.minimum(pu, 1.0 - pu) / panels_x,
                          np.minimum(pv, 1.0 - pv) / panels_y)
        joint = 1.0 - smoothstep(0.004, 0.012, edge)
        weld = joint * (0.62 + 0.38 * np.sin(np.where(
            np.minimum(pu, 1.0 - pu) / panels_x < np.minimum(pv, 1.0 - pv) / panels_y,
            y, x) * 120.0))
        panel_id = (np.floor(u * panels_x).astype(np.int64)
                    + np.floor(v * panels_y).astype(np.int64) * panels_x)
        panel_bias = (hash01(panel_id, seed ^ 0x9A17) - 0.5) * 0.7
        streaks = stripe_noise(u, seed ^ 0xB07A11, 5)
        drip = np.clip(streaks * 1.8 - 0.55, 0, 1) * np.exp(-pv * 1.5)
        rust = np.clip((1.0 - smoothstep(0.006, 0.085, edge)) * 0.85
                       + drip * 1.3 + (n1 - 0.55) * 1.9 + (n2 - 0.5) * 0.4 + panel_bias, 0, 1)
        # Croute ecaillee : cellules de bruit a bords nets, acier a nu entre elles.
        cells = cell_values(size, 48, seed ^ 0xEC41)
        crust = ((cells + (fine - 0.5) * 0.25) < rust * 1.1).astype(np.float32)
        stain = np.clip(np.clip(rust * 1.2 - crust, 0, 1) * 0.35
                        + np.clip(drip * 2.0 - crust, 0, 1) * 0.65, 0, 1)
        steel = rgb((0.46, 0.50, 0.55), size) * (0.72 + fine[..., None] * 0.28)
        rust_color = blend(rgb((0.16, 0.05, 0.02), size), rgb((0.62, 0.24, 0.055), size), n2)
        base = blend(steel, rust_color, np.clip(crust + stain, 0, 1))
        base *= 1.0 - joint[..., None] * 0.30
        height = (weld * 0.10 - joint * 0.045
                  + crust * (0.055 + (n2 - 0.5) * 0.07) + (fine - 0.5) * 0.02)
        rough = np.clip(0.28 + crust * 0.55 + stain * 0.35 + joint * 0.12 + fine * 0.08, 0, 1)
        metal = np.clip(1.0 - crust * 0.95 - stain * 0.7, 0, 1)
        normal_strength = 5.0
    elif token in ("oak_planks", "walnut_planks", "bamboo_slats"):
        vertical = token != "oak_planks"
        axis = u if vertical else v
        across = v if vertical else u
        boards = 12 if token == "bamboo_slats" else 7
        seam = np.exp(-(np.minimum(np.mod(across * boards, 1.0), 1.0 - np.mod(across * boards, 1.0)) / 0.035) ** 2)
        grain = np.sin(axis * np.pi * (52 if token == "bamboo_slats" else 34) + (n1 - 0.5) * 9.0) * 0.5 + 0.5
        knots = np.exp(-((np.mod(axis * 5.0 + n2 * 0.2, 1.0) - 0.5) ** 2 / 0.010
                         + (np.mod(across * boards, 1.0) - 0.5) ** 2 / 0.06))
        colors = {
            "oak_planks": ((0.20, 0.075, 0.024), (0.72, 0.42, 0.19)),
            "walnut_planks": ((0.055, 0.018, 0.010), (0.34, 0.14, 0.055)),
            "bamboo_slats": ((0.34, 0.18, 0.055), (0.84, 0.62, 0.28)),
        }
        base = blend(rgb(colors[token][0], size), rgb(colors[token][1], size), grain * 0.74 + n2 * 0.26)
        base *= 1.0 - seam[..., None] * 0.68 - knots[..., None] * 0.22
        height = (grain - 0.5) * 0.07 - seam * 0.18 - knots * 0.05
        rough = np.clip(0.42 + fine * 0.22 + seam * 0.18, 0, 1)
        normal_strength = 4.0
    elif token == "stained_glass":
        f0 = np.sin(x * 5.0 + np.sin(y * 3.0))
        f1 = np.sin(y * 7.0 - np.sin(x * 4.0) * 1.5)
        f2 = np.sin((x + y) * 4.0 + n1 * 2.0)
        lead = np.exp(-(np.minimum.reduce((np.abs(f0), np.abs(f1), np.abs(f2))) / 0.11) ** 2)
        palette = np.stack((0.20 + n1 * 0.80, 0.08 + n2 * 0.62, 0.32 + (1.0 - n1) * 0.68), axis=-1)
        base = palette * (1.0 - lead[..., None] * 0.94) + lead[..., None] * 0.015
        height = lead * 0.18 + (fine - 0.5) * 0.02
        rough = np.clip(0.08 + lead * 0.52 + fine * 0.06, 0, 1)
        metal = lead * 0.92
        emissive = (1.0 - lead) * (0.18 + n2 * 0.52)
        normal_strength = 4.5
    elif token == "mosaic_glass":
        lines = grid_lines(u, v, 24, 24, 0.048)
        values = cell_values(size, 24, seed)
        palette_a = np.stack((0.10 + values * 0.25, 0.22 + values * 0.62, 0.82 + values * 0.18), axis=-1)
        palette_b = np.stack((0.66 + values * 0.30, 0.08 + values * 0.24, 0.72 + values * 0.26), axis=-1)
        base = blend(palette_a, palette_b, (cell_values(size, 24, seed ^ 12) > 0.52).astype(np.float32))
        base *= 1.0 - lines[..., None] * 0.78
        height = (1.0 - lines) * 0.08 - lines * 0.12
        rough = 0.13 + lines * 0.44
        emissive = (1.0 - lines) * (0.10 + values * 0.28)
        normal_strength = 4.0
    elif token in ("neon_liquid", "molten_gold"):
        flow = np.sin(x * 3.0 + np.sin(y * 2.0 + n1 * 2.0) * 2.4) + np.cos(y * 4.0 - n2 * 4.0)
        veins = np.exp(-(np.abs(flow) / 0.38) ** 2)
        if token == "neon_liquid":
            base = blend(rgb((0.018, 0.025, 0.12), size), rgb((0.03, 0.78, 1.0), size), veins)
            base = blend(base, rgb((1.0, 0.025, 0.56), size), np.clip((n2 - 0.58) * 2.2, 0, 1))
            metal[:] = 0.18
            emissive = np.clip(veins * 0.9 + n2 * 0.15, 0, 1)
            rough = 0.08 + (1.0 - veins) * 0.24
        else:
            base = blend(rgb((0.18, 0.035, 0.004), size), rgb((1.0, 0.56, 0.055), size), 0.35 + veins * 0.65)
            metal[:] = 1.0
            emissive = veins * 0.18
            rough = 0.05 + (1.0 - veins) * 0.25
        height = (flow * 0.04 + n1 * 0.08)
        normal_strength = 5.0
    elif token == "glazed_brick":
        mortar = grid_lines(u, v, 7, 12, 0.038, offset_rows=True)
        variation = cell_values(size, 12, seed)
        base = rgb((0.92, 0.43, 0.035), size) * (0.72 + variation[..., None] * 0.30)
        base = blend(base, rgb((0.09, 0.06, 0.07), size), mortar)
        height = (1.0 - mortar) * 0.11 - mortar * 0.14 + (fine - 0.5) * 0.018
        rough = 0.16 + mortar * 0.52 + fine * 0.06
        normal_strength = 5.0
    elif token == "led_tiles":
        lines = grid_lines(u, v, 32, 24, 0.060)
        lit = cell_values(size, 32, seed)
        hue = cell_values(size, 32, seed ^ 0x1337)
        base = np.stack((0.02 + hue * 0.20, 0.08 + (1.0 - hue) * 0.42, 0.22 + hue * 0.68), axis=-1)
        base *= 1.0 - lines[..., None] * 0.88
        emissive = (1.0 - lines) * np.where(lit > 0.57, 0.95, 0.11)
        height = (1.0 - lines) * 0.07 - lines * 0.11
        rough = 0.12 + lines * 0.38
        metal = lines * 0.65
        normal_strength = 3.5
    elif token == "gold_foil":
        # Feuille d'or froissee : facettes anguleuses par ondes triangulaires
        # superposees (aretes nettes), variation de reflet par facette.
        folds = ((9, 4, 0.30, 0.9), (5, 11, 0.24, 1.3), (13, -6, 0.18, 2.6),
                 (7, -13, 0.12, 4.1), (17, 8, 0.09, 5.5), (23, -10, 0.07, 0.4))
        crumple = np.zeros((size, size), dtype=np.float32)
        for freq_u, freq_v, weight, phase in folds:
            crumple += weight * tri_wave(u * freq_u + v * freq_v + phase + n1 * 0.45)
        crumple = (crumple - 0.5) * 0.34
        # Pente locale (constante par facette) -> valeur pseudo-par-facette,
        # calculee sur les plis seuls avant le micro-grain.
        slope_x = (np.roll(crumple, -1, axis=1) - np.roll(crumple, 1, axis=1)) * size * 0.5
        slope_y = (np.roll(crumple, -1, axis=0) - np.roll(crumple, 1, axis=0)) * size * 0.5
        facet = np.sin(slope_x * 2.3 + slope_y * 4.1) * 0.5 + 0.5
        sparkle = np.sin(slope_x * 5.3 - slope_y * 3.7) * 0.5 + 0.5
        height = crumple + (fine - 0.5) * 0.012
        lit = np.clip(crumple * 4.2 + 0.55, 0, 1)
        base = rgb((1.0, 0.60, 0.09), size) * (0.44 + lit[..., None] * 0.34 + facet[..., None] * 0.26)
        rough = np.clip(0.06 + facet * 0.20 + sparkle * 0.10 + (1.0 - lit) * 0.06, 0, 1)
        metal[:] = 1.0
        normal_strength = 14.0
    elif token == "gold_plaster":
        # Platre taloche : coups de taloche arques, micro-fissures,
        # plaques partielles de feuille d'or (carres de pose ronges).
        strokes = (np.abs(np.sin(x * 3.0 + np.sin(y * 2.0 + n1 * 3.0) * 2.2)) * 0.45
                   + np.abs(np.sin(y * 4.0 + np.sin(x * 3.0 - n2 * 2.5) * 1.8 + 2.1)) * 0.35
                   + np.abs(np.sin((x - y) * 2.0 + n1 * 4.0)) * 0.20)
        crack_zone = smoothstep(0.42, 0.68, n2)
        cracks = np.maximum(
            np.exp(-(np.abs(np.sin(x * 5.0 + n2 * 6.0) + np.cos(y * 4.0 - n1 * 5.0)) / 0.028) ** 2),
            np.exp(-(np.abs(np.sin(x * 7.0 - n1 * 5.0) - np.cos(y * 6.0 + n2 * 4.0)) / 0.022) ** 2)) \
            * crack_zone
        # Feuille d'or : plaques organiques a bord franc + joints de pose discrets.
        n3 = periodic_noise(x, y, seed ^ 0x3D9F, 5)
        leaf = smoothstep(0.52, 0.585, n3 * 0.82 + n1 * 0.18)
        sheet_seams = grid_lines(u, v, 8, 8, 0.008) * leaf
        plaster = blend(rgb((0.42, 0.32, 0.22), size), rgb((0.68, 0.57, 0.40), size),
                        strokes * 0.72 + n1 * 0.28)
        gold = rgb((1.0, 0.72, 0.22), size) * (0.68 + strokes[..., None] * 0.26
                                               + fine[..., None] * 0.14)
        base = blend(plaster, gold, leaf)
        base *= 1.0 - cracks[..., None] * 0.38 - sheet_seams[..., None] * 0.18
        height = ((strokes - 0.5) * 0.16 + (fine - 0.5) * 0.025) * (1.0 - leaf * 0.55) \
            - cracks * 0.05 + leaf * 0.015 - sheet_seams * 0.008
        rough = np.clip(0.62 - leaf * 0.44 + strokes * 0.14 + cracks * 0.20
                        + sheet_seams * 0.10 + fine * 0.08, 0, 1)
        metal = leaf * 0.95
        normal_strength = 5.5
    elif token == "chrome_panels":
        seams = grid_lines(u, v, 5, 6, 0.014)
        base = rgb((0.78, 0.84, 0.94), size) * (0.82 + n1[..., None] * 0.18)
        base *= 1.0 - seams[..., None] * 0.65
        height = -seams * 0.12 + (fine - 0.5) * 0.01
        rough = 0.035 + seams * 0.32 + fine * 0.025
        metal[:] = 1.0
    elif token == "ceramic_pearl":
        # Carrelage ceramique nacre : tuiles biseautees, joints fins sombres,
        # degrade irise oriente differemment par tuile.
        tiles = 12
        tu = u * tiles
        tv = v * tiles
        iu = np.floor(tu).astype(np.int64)
        iv = np.floor(tv).astype(np.int64)
        fu = tu - iu
        fv = tv - iv
        edge = np.minimum(np.minimum(fu, 1.0 - fu), np.minimum(fv, 1.0 - fv))
        joint = 1.0 - smoothstep(0.020, 0.050, edge)
        bevel = smoothstep(0.032, 0.16, edge)
        tile_id = iu + iv * tiles
        hue = hash01(tile_id, seed)
        swirl = hash01(tile_id, seed ^ 0x9E37) * np.pi * 2.0
        grad = (fu - 0.5) * np.cos(swirl) + (fv - 0.5) * np.sin(swirl)
        phase = hue * np.pi * 2.0 + grad * np.pi * 1.7 + n1 * 0.7
        pearl = np.stack((np.sin(phase), np.sin(phase + 2.094), np.sin(phase + 4.189)),
                         axis=-1) * 0.5 + 0.5
        base = rgb((0.86, 0.85, 0.88), size) * (0.92 + (hue[..., None] - 0.5) * 0.13)
        base = base + pearl * 0.14 - 0.055
        base = blend(base, rgb((0.22, 0.21, 0.23), size), joint)
        height = bevel * 0.10 - joint * 0.055 + (fine - 0.5) * 0.004
        rough = np.clip(0.07 + (1.0 - bevel) * 0.24 + joint * 0.42 + (fine - 0.5) * 0.05, 0, 1)
        emissive = bevel * 0.03
        normal_strength = 5.0
    elif token == "wet_concrete":
        # Beton banche : lignes de coffrage horizontales, trous de banche en
        # grille, pores fins, coulures humides (BC fonce + roughness basse).
        rows = 5
        pv = np.mod(v * rows, 1.0)
        board = 1.0 - smoothstep(0.005, 0.014, np.minimum(pv, 1.0 - pv) / rows)
        hole_d = np.sqrt((np.mod(u * 4.0, 1.0) - 0.5) ** 2 / 16.0
                         + (np.mod(v * 3.0, 1.0) - 0.5) ** 2 / 9.0)
        hole = 1.0 - smoothstep(0.011, 0.019, hole_d)
        pores = smoothstep(0.34, 0.24, fine)
        streaks = stripe_noise(u, seed ^ 0x33C7, 5)
        streaks_fine = stripe_noise(u, seed ^ 0x77D2, 6)
        damp = np.clip(np.clip(streaks * 1.1 + streaks_fine * 0.7 - 0.72, 0, 1)
                       * np.exp(-pv * 1.2) * 1.5
                       + np.clip((n1 - 0.56) * 2.2, 0, 1) * 0.45, 0, 1)
        damp = smoothstep(0.10, 0.55, damp)
        efflo = (smoothstep(0.22, 0.42, damp) * (1.0 - smoothstep(0.52, 0.74, damp))
                 * np.clip((fine - 0.45) * 3.0, 0, 1))
        # Leger decalage de hauteur par planche de coffrage.
        row_step = (hash01(np.floor(v * rows).astype(np.int64), seed ^ 0x0B0A) - 0.5) * 0.022
        base = blend(rgb((0.25, 0.26, 0.28), size), rgb((0.37, 0.38, 0.40), size),
                     n2 * 0.7 + fine * 0.3)
        base *= 1.0 - damp[..., None] * 0.40 - board[..., None] * 0.16 - hole[..., None] * 0.55
        base += efflo[..., None] * np.asarray((0.09, 0.09, 0.08), dtype=np.float32)
        height = (-board * 0.05 - hole * 0.16 - pores * 0.035 + row_step
                  + (fine - 0.5) * 0.025 + (n1 - 0.5) * 0.02)
        rough = np.clip(0.72 - damp * 0.52 + pores * 0.10 + efflo * 0.14 + fine * 0.10, 0, 1)
        normal_strength = 5.0
    elif token == "copper_patina":
        # Plaques de cuivre rivetees : la patine ronge depuis joints et bords
        # (distance aux joints + bruit) et coule verticalement.
        plates_x, plates_y = 3, 4
        pu = np.mod(u * plates_x, 1.0)
        pv = np.mod(v * plates_y, 1.0)
        du = np.minimum(pu, 1.0 - pu) / plates_x
        dv = np.minimum(pv, 1.0 - pv) / plates_y
        edge = np.minimum(du, dv)
        joint = 1.0 - smoothstep(0.004, 0.011, edge)
        riv_v = np.exp(-((du / 0.0085) ** 2
                         + (((np.mod(v * plates_y * 5.0, 1.0) - 0.5) / (plates_y * 5.0)) / 0.0085) ** 2))
        riv_h = np.exp(-((dv / 0.0085) ** 2
                         + (((np.mod(u * plates_x * 6.0, 1.0) - 0.5) / (plates_x * 6.0)) / 0.0085) ** 2))
        rivets = np.maximum(riv_v, riv_h)
        plate_id = (np.floor(u * plates_x).astype(np.int64)
                    + np.floor(v * plates_y).astype(np.int64) * plates_x)
        plate_bias = (hash01(plate_id, seed ^ 0xC0FE) - 0.5) * 0.85
        streaks = stripe_noise(u, seed ^ 0x51AB, 5)
        drip = np.clip(streaks * 1.7 - 0.50, 0, 1) * np.exp(-pv * 1.7)
        patina = np.clip((1.0 - smoothstep(0.006, 0.10, edge)) * 0.85 + drip * 1.3
                         + (n1 - 0.52) * 1.7 + (n2 - 0.5) * 0.5 + plate_bias, 0, 1)
        patina = smoothstep(0.20, 0.70, patina) * (1.0 - rivets * 0.7)
        copper = blend(rgb((0.62, 0.25, 0.10), size), rgb((0.95, 0.52, 0.22), size), fine)
        verdigris = blend(rgb((0.09, 0.27, 0.21), size), rgb((0.28, 0.62, 0.50), size), n2)
        base = blend(copper, verdigris, patina)
        base *= 1.0 - joint[..., None] * 0.45
        base += rivets[..., None] * np.asarray((0.12, 0.07, 0.03), dtype=np.float32)
        height = (-joint * 0.09 + rivets * 0.15 + patina * (0.045 + (n2 - 0.5) * 0.09)
                  + (n1 - 0.5) * 0.06 + (fine - 0.5) * 0.012 + patina * (fine - 0.5) * 0.05)
        rough = np.clip(0.24 + patina * 0.50 + joint * 0.18 - rivets * 0.10 + fine * 0.06, 0, 1)
        metal = np.clip(1.0 - patina * 0.94, 0, 1)
        normal_strength = 5.0
    elif token == "carbon_fiber":
        # Serge 2x2 : meches chaine/trame alternees en diagonale, bombe
        # cylindrique par meche, filaments et reflet anisotrope par direction.
        tows = 28  # multiple de 4 pour boucler le motif twill
        tu = u * tows
        tv = v * tows
        iu = np.floor(tu).astype(np.int64)
        iv = np.floor(tv).astype(np.int64)
        fu = tu - iu
        fv = tv - iv
        warp_top = np.mod(iu - iv, 4) < 2  # chaine dessus sur la diagonale twill
        arc_w = np.clip(np.sin(np.pi * np.mod(tv - (iu - 1), 4.0) / 2.0), 0.0, 1.0)
        arc_f = np.clip(np.sin(np.pi * np.mod(tu - (iv + 2), 4.0) / 2.0), 0.0, 1.0)
        bump_w = np.sin(np.pi * fu) * (0.55 + 0.45 * arc_w)
        bump_f = np.sin(np.pi * fv) * (0.55 + 0.45 * arc_f)
        bump = np.where(warp_top, bump_w, bump_f).astype(np.float32)
        # Filaments paralleles a la meche + variation subtile par fil.
        fils = (np.where(warp_top, np.sin(fu * np.pi * 14.0), np.sin(fv * np.pi * 14.0))
                * 0.5 + 0.5).astype(np.float32)
        tow_var = hash01(np.where(warp_top, iu, iv + 4096), seed)
        # Reflet anisotrope : l'eclat glisse le long de la meche exposee.
        sheen = np.where(warp_top,
                         bump_w * (0.55 + 0.45 * np.sin(y * 3.0 + tow_var * 6.28)),
                         bump_f * (0.55 + 0.45 * np.sin(x * 3.0 + tow_var * 6.28))).astype(np.float32)
        shade = (0.30 + bump * 0.62 + sheen * 0.45 + (fils - 0.5) * 0.22
                 + (tow_var - 0.5) * 0.12 + (fine - 0.5) * 0.05)
        base = rgb((0.085, 0.092, 0.105), size) * np.clip(shade, 0.06, 1.8)[..., None]
        height = bump * 0.16 - 0.04 + (fils - 0.5) * 0.010
        rough = np.clip(0.42 - bump * 0.20 - sheen * 0.10 + (1.0 - fils) * 0.05, 0, 1)
        metal = 0.22 + bump * 0.18
        normal_strength = 5.0
    elif token == "obsidian_mirror":
        veins = np.exp(-(np.abs(np.sin(x * 2.0 + n1 * 4.0) + np.cos(y * 3.0 - n2 * 3.0)) / 0.18) ** 2)
        base = blend(rgb((0.004, 0.003, 0.012), size), rgb((0.15, 0.015, 0.26), size), veins * 0.55)
        height = veins * 0.035 + (fine - 0.5) * 0.008
        rough = 0.025 + (1.0 - veins) * 0.075
        emissive = veins * 0.025

    base = np.clip(base, 0.0, 1.0)
    height = np.nan_to_num(height).astype(np.float32)
    rough = np.clip(rough, 0.025, 1.0).astype(np.float32)
    metal = np.clip(metal, 0.0, 1.0).astype(np.float32)
    emissive = np.clip(emissive, 0.0, 1.0).astype(np.float32)
    normal = normal_from_height(height, normal_strength)
    cavity = np.abs(height - np.roll(height, 1, axis=0)) + np.abs(height - np.roll(height, 1, axis=1))
    ao = np.clip(1.0 - cavity * 1.8, 0.30, 1.0)
    orme = np.stack((ao, rough, metal, emissive), axis=-1)
    return base, normal, orme


def save_map(path, array):
    pixels = np.clip(np.rint(array * 255.0), 0, 255).astype(np.uint8)
    Image.fromarray(pixels).save(path, optimize=True, compress_level=7)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--size", type=int, default=1024)
    args = parser.parse_args()
    if args.size < 128 or args.size > 4096 or args.size & (args.size - 1):
        raise SystemExit("--size must be a power of two between 128 and 4096")

    args.output.mkdir(parents=True, exist_ok=True)
    manifest = {
        "schema": 1,
        "generator": "Ricochey deterministic procedural PBR generator",
        "provenance": "Original mathematical textures; no source photograph is embedded or sampled.",
        "size": args.size,
        "styles": {},
    }
    for token in STYLES:
        destination = args.output / token
        destination.mkdir(parents=True, exist_ok=True)
        base, normal, orme = style_maps(token, args.size)
        files = {
            "BC": destination / f"T_{token}_BC.png",
            "N": destination / f"T_{token}_N.png",
            "ORME": destination / f"T_{token}_ORME.png",
        }
        save_map(files["BC"], base)
        save_map(files["N"], normal)
        save_map(files["ORME"], orme)
        manifest["styles"][token] = {
            key: {
                "file": value.name,
                "sha256": hashlib.sha256(value.read_bytes()).hexdigest(),
            }
            for key, value in files.items()
        }
        print(f"generated {token}")
    (args.output / "manifest.json").write_text(
        json.dumps(manifest, indent=2, sort_keys=True) + "\n",
        encoding="utf-8",
    )


if __name__ == "__main__":
    main()
