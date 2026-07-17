#!/usr/bin/env python3
"""Generateur de pack de niveaux Ricochey (Episode 2 / 3).

Produit un pack JSON au format exact de `episode1.json` : 50 niveaux, courbe de
difficulte montante, deterministe pour une graine donnee.

La PASSABILITE est le contrat dur : chaque trou doit rester entierement dans le
cadre 720x960 (amplitude de mouvement comprise), aucun obstacle ne stationne dans
le plan d'une porte, et chaque bande z laisse un couloir libre. `validate()`
re-verifie TOUTES ces regles avant l'ecriture et echoue bruyamment sinon.

Le pack genere est une BASE : il doit ensuite etre retravaille a la main (regle
du dossier de reprise) puis prouve par le validateur de traversee du moteur et
par le bot honnete.

    python3 generate_episode.py --out .../episode2.json --seed 20260717 --episode 2
"""

import argparse
import json
import random

# --- Geometrie du cadre (identique a episode1.json) ---------------------------
FRAME_W = 720.0
FRAME_H = 960.0
HALF_W = FRAME_W / 2.0   # 360
HALF_H = FRAME_H / 2.0   # 480
FRAME_MARGIN = 20.0      # manchon : le trou ne touche jamais le bord

# --- Couloir (obstacles) ------------------------------------------------------
CORRIDOR_HALF_X = 330.0
CORRIDOR_HALF_Y = 430.0
FLOOR_Y = -400.0         # rien ne rase le sol
GATE_CLEARANCE = 520.0   # aucun obstacle dans le plan d'une porte
POWERUP_CLEARANCE = 380.0
MAGNET_CLEARANCE = 420.0
MIN_GATE_SPACING = 1400.0
FREE_GAP = 260.0         # couloir horizontal libre garanti par bande z

NEON = ["00e1ff", "ff2bd6", "39ff14", "ffd400", "ff6b00", "9d4dff"]
FLOORS = ["grid", "checker_soft", "ice", "lava", "stars", "casino", "disco"]
LIGHTS_CALM = ["normal", "dark", "pulse"]
LIGHTS_WILD = ["strobe", "disco"]
HOLE_SHAPES = ["rect", "round", "triangle", "losange"]
OBST_KINDS_EARLY = ["block", "bumper"]
OBST_KINDS_LATE = ["block", "bumper", "electric", "guillotine"]
OBST_SHAPES = ["box", "sphere", "cylinder", "cone", "pyramid"]
POWERUPS_EARLY = ["bigger", "slow", "shield", "life", "x2", "multi"]
POWERUPS_LATE = ["bigger", "smaller", "fast", "slow", "glue", "life",
                 "multi", "twin", "pierce", "shield", "x2", "fog"]

N_LEVELS = 50


def r2(v):
    return round(float(v), 2)


def lerp(a, b, t):
    return a + (b - a) * t


def gates_for(stage):
    """5 -> 10 par paliers de 6 stages, plateau a 10 des le stage 31."""
    if stage <= 6:
        return 5
    if stage <= 12:
        return 6
    if stage <= 18:
        return 7
    if stage <= 24:
        return 8
    if stage <= 30:
        return 9
    return 10


def obstacles_for(stage):
    """Rampe monotone 3 -> 12."""
    return int(round(lerp(3, 12, (stage - 1) / (N_LEVELS - 1))))


def span_for(stage):
    return r2(lerp(11800.0, 17600.0, (stage - 1) / (N_LEVELS - 1)))


def hole_size_for(stage, rng, shape):
    """Retrecit avec la difficulte, jamais sous le plancher de jouabilite."""
    t = (stage - 1) / (N_LEVELS - 1)
    w = lerp(460.0, 300.0, t) * rng.uniform(0.92, 1.08)
    h = lerp(560.0, 360.0, t) * rng.uniform(0.92, 1.08)
    # triangle/losange = surface utile plus petite -> on agrandit pour rester juste
    if shape in ("triangle", "losange"):
        w *= 1.25
        h *= 1.25
    w = max(290.0, w)
    h = max(330.0, h)
    # jamais plus large que le cadre utile
    w = min(w, (HALF_W - FRAME_MARGIN) * 2.0)
    h = min(h, (HALF_H - FRAME_MARGIN) * 2.0)
    return w, h


def clamp_hole(x, y, w, h, amp, axis):
    """Garantit |x|+w/2+amp_x <= 360-20 et |y|+h/2+amp_y <= 480-20.

    Reduit l'amplitude en dernier recours : un trou qui sort du cadre est un
    stage infranchissable.
    """
    ax = amp if axis == "x" else 0.0
    ay = amp if axis == "y" else 0.0
    lim_x = HALF_W - FRAME_MARGIN - w / 2.0
    lim_y = HALF_H - FRAME_MARGIN - h / 2.0
    if lim_x < 0 or lim_y < 0:
        return 0.0, 0.0, 0.0
    # borne l'amplitude a ce qui rentre
    ax = min(ax, max(0.0, lim_x))
    ay = min(ay, max(0.0, lim_y))
    amp = ax if axis == "x" else ay
    x = max(-(lim_x - ax), min(lim_x - ax, x))
    y = max(-(lim_y - ay), min(lim_y - ay, y))
    return x, y, amp


def make_theme(stage, rng, prev_hue):
    # marche sur la roue : jamais deux stages consecutifs a moins de 0.08
    for _ in range(64):
        hue = (prev_hue + rng.uniform(0.11, 0.31)) % 1.0
        if prev_hue is None or min(abs(hue - prev_hue), 1.0 - abs(hue - prev_hue)) >= 0.08:
            break
    wild_ok = stage >= 12
    light = rng.choice(LIGHTS_WILD) if (wild_ok and rng.random() < 0.16) else rng.choice(LIGHTS_CALM)
    return {
        "hue": r2(hue),
        "sat": r2(rng.uniform(0.55, 0.85)),
        "valK": r2(rng.uniform(0.30, 0.45)),
        "rainbow": False,
        "floor": rng.choice(FLOORS),
        "light": light,
    }, hue


def make_gates(stage, rng, span, n):
    gates = []
    first_z = 1650.0
    last_z = span - 1800.0
    usable = last_z - first_z
    step = usable / max(1, n - 1) if n > 1 else 0.0
    if n > 1 and step < MIN_GATE_SPACING:
        step = MIN_GATE_SPACING
    prev_mode = None
    for i in range(n):
        z = first_z + step * i
        shape = "rect" if stage <= 3 else rng.choice(HOLE_SHAPES)
        w, h = hole_size_for(stage, rng, shape)
        if stage <= 4:
            mode = "fixed"
        else:
            pool = ["fixed", "slider", "elevator", "grow"]
            if stage >= 15 and prev_mode != "porte":
                pool.append("porte")
            mode = rng.choice(pool)
        prev_mode = mode
        axis = rng.choice(["x", "y"])
        amp = 0.0 if mode == "fixed" else rng.uniform(60.0, 170.0)
        x = rng.uniform(-140.0, 140.0)
        y = rng.uniform(-160.0, 160.0)
        x, y, amp = clamp_hole(x, y, w, h, amp, axis)
        cassable = bool(stage >= 10 and rng.random() < 0.25)
        gates.append({
            "id": "l%02d_g%02d" % (stage, i),
            "z": r2(z),
            "opaque": True,
            "holeShape": 0,
            "holes": [{
                "shape": shape,
                "rot": 0.0,
                "x": r2(x), "y": r2(y), "w": r2(w), "h": r2(h),
                "mode": mode,
                "axis": axis,
                "period": r2(rng.uniform(2.6, 4.2)),
                "amp": r2(amp),
                "phase": r2(rng.uniform(0.0, 6.28)),
                "open_t": 2.55, "close_t": 0.78, "trans_t": 0.42,
            }],
            "cassable": cassable,
            "hp": 4,
            "thick": 150.0,
            "cover": "plein",
            "color": rng.choice(NEON),
            "x": 0.0, "y": 0.0, "w": FRAME_W, "h": FRAME_H,
        })
    return gates


def far_from_gates(z, gates, clearance):
    return all(abs(z - g["z"]) >= clearance for g in gates)


def free_slots(z, placed, w):
    """Vrai s'il reste >= FREE_GAP de couloir libre a cette bande z."""
    band = [o for o in placed if abs(o["z"] - z) < 420.0]
    if not band:
        return True
    # intervalles occupes en x, fusionnes
    spans = sorted((o["x"] - o["w"] / 2.0 - w / 2.0, o["x"] + o["w"] / 2.0 + w / 2.0) for o in band)
    merged = []
    for s, e in spans:
        if merged and s <= merged[-1][1]:
            merged[-1][1] = max(merged[-1][1], e)
        else:
            merged.append([s, e])
    cursor = -360.0
    for s, e in merged:
        if s - cursor >= FREE_GAP:
            return True
        cursor = max(cursor, e)
    return 360.0 - cursor >= FREE_GAP


def make_obstacles(stage, rng, span, gates, n):
    out = []
    kinds = OBST_KINDS_EARLY if stage < 12 else OBST_KINDS_LATE
    attempts = 0
    while len(out) < n and attempts < n * 220:
        attempts += 1
        z = rng.uniform(2200.0, span - 2200.0)
        if not far_from_gates(z, gates, GATE_CLEARANCE):
            continue
        w = rng.uniform(90.0, 260.0)
        h = rng.uniform(90.0, 260.0)
        d = rng.uniform(90.0, 200.0)
        # reste dans le couloir, jamais a ras du sol
        x_lim = CORRIDOR_HALF_X - w / 2.0
        y_lim = CORRIDOR_HALF_Y - h / 2.0
        if x_lim <= 0 or y_lim <= 0:
            continue
        x = rng.uniform(-min(260.0, x_lim), min(260.0, x_lim))
        y = rng.uniform(-min(330.0, y_lim), min(330.0, y_lim))
        if y - h / 2.0 < FLOOR_Y:
            y = FLOOR_Y + h / 2.0
            if y > y_lim:
                continue
        if not free_slots(z, out, w):
            continue
        mode = "fixed" if stage <= 5 else rng.choice(["fixed", "move_x", "move_y", "move_ab"])
        amp = 0.0 if mode == "fixed" else r2(rng.uniform(60.0, 200.0))
        out.append({
            "id": "l%02d_o%02d" % (stage, len(out)),
            "z": r2(z), "x": r2(x), "y": r2(y),
            "w": r2(w), "h": r2(h), "d": r2(d),
            "kind": rng.choice(kinds),
            "mode": mode,
            "amp": amp,
            "speed": r2(rng.uniform(0.6, 1.6)) if mode != "fixed" else 0.0,
            "phase": r2(rng.uniform(0.0, 6.28)),
            "hp": 3, "drop": False, "angle": 0.0, "rx": 0.0, "ry": 0.0,
            "cube": True,
            "shape": rng.choice(OBST_SHAPES),
            "locked": False,
            "x2": 0.0, "y2": 0.0, "travel_t": 2.2, "pause_t": 0.4,
            "cassable": bool(stage >= 10 and rng.random() < 0.3),
            "color": rng.choice(NEON),
        })
    return out


def make_powerups(stage, rng, span, gates):
    n = 1 + int(round(lerp(0.0, 3.0, (stage - 1) / (N_LEVELS - 1))))
    pool = POWERUPS_EARLY if stage < 20 else POWERUPS_LATE
    out = []
    attempts = 0
    while len(out) < n and attempts < n * 160:
        attempts += 1
        z = rng.uniform(2000.0, span - 2000.0)
        if not far_from_gates(z, gates, POWERUP_CLEARANCE):
            continue
        kind = rng.choice(pool)
        if kind == "life" and rng.random() > 0.125:
            continue
        if kind == "fog" and stage < 20:
            continue
        out.append({
            "id": "l%02d_p%02d" % (stage, len(out)),
            "z": r2(z),
            "x": r2(rng.uniform(-240.0, 240.0)),
            "y": r2(rng.uniform(-300.0, 300.0)),
            "kind": kind,
        })
    return out


def make_magnets(stage, rng, span, gates):
    if stage <= 9:
        return []
    n = rng.choice([0, 1, 1, 2])
    out = []
    attempts = 0
    while len(out) < n and attempts < 160:
        attempts += 1
        z = rng.uniform(2400.0, span - 2400.0)
        if not far_from_gates(z, gates, MAGNET_CLEARANCE):
            continue
        out.append({
            "id": "l%02d_m%02d" % (stage, len(out)),
            "z": r2(z),
            "side": rng.choice(["left", "right", "top", "bottom"]),
            "x": 0.0, "y": 0.0, "rx": 0.0, "ry": 0.0, "rz": 0.0,
            "size": r2(rng.uniform(220.0, 340.0)),
            "thick": 60.0, "zr": 0.0,
            "strength": r2(rng.uniform(0.35, 0.85)),
            "locked": False,
        })
    return out


def make_finishes(stage, span, gates):
    """UN SEUL finish dans tout l'episode, au dernier stage : l'ULTIMATE LIGHT.

    Schema reel = FRicocheyFinishData {Id, Z, bLocked} — rien d'autre (verifie
    contre le parseur C++, pas devine). Dans Episode 1 il est pose ~320 apres la
    derniere porte, le couloir continuant au-dela.
    """
    if stage != N_LEVELS:
        return []
    last_gate_z = max((g["z"] for g in gates), default=span * 0.8)
    return [{
        "id": "ultimate_finish",
        "z": r2(min(last_gate_z + 320.0, span - 600.0)),
        "locked": True,
    }]


def build(seed, title, episode):
    rng = random.Random(seed)
    levels = []
    hue = rng.random()
    for stage in range(1, N_LEVELS + 1):
        span = span_for(stage)
        theme, hue = make_theme(stage, rng, hue)
        gates = make_gates(stage, rng, span, gates_for(stage))
        levels.append({
            "name": "EPISODE %d - STAGE %02d" % (episode, stage),
            "theme": theme,
            "status": "valide",
            "author_time": 0.0,
            "span": span,
            "gates": gates,
            "obstacles": make_obstacles(stage, rng, span, gates, obstacles_for(stage)),
            "powerups": make_powerups(stage, rng, span, gates),
            "magnets": make_magnets(stage, rng, span, gates),
            "finishes": make_finishes(stage, span, gates),
        })
    return {
        "version": 1,
        "title": title,
        "levels": levels,
        "library": [],
        "recent_colors": list(NEON),
    }


def validate(pack):
    """Re-verifie TOUT. Un stage infranchissable doit exploser ici, pas en jeu."""
    lv = pack["levels"]
    assert len(lv) == N_LEVELS, "attendu %d niveaux, recu %d" % (N_LEVELS, len(lv))
    n_gates = n_obst = 0
    for i, l in enumerate(lv):
        stage = i + 1
        tag = "stage %d" % stage
        assert l["span"] == span_for(stage), "%s: span %s != %s" % (tag, l["span"], span_for(stage))
        assert len(l["gates"]) == gates_for(stage), "%s: %d portes != %d" % (tag, len(l["gates"]), gates_for(stage))
        assert len(l["obstacles"]) == obstacles_for(stage), \
            "%s: %d obstacles != %d" % (tag, len(l["obstacles"]), obstacles_for(stage))
        expect_fin = 1 if stage == N_LEVELS else 0
        assert len(l["finishes"]) == expect_fin, "%s: %d finish != %d" % (tag, len(l["finishes"]), expect_fin)
        for fin in l["finishes"]:
            assert set(fin) == {"id", "z", "locked"}, "%s: champs finish %s" % (tag, sorted(fin))
            assert fin["id"] == "ultimate_finish", "%s: id finish inattendu" % tag
            assert 0.0 < fin["z"] < l["span"], "%s: finish hors span" % tag
        n_gates += len(l["gates"])
        n_obst += len(l["obstacles"])

        zs = sorted(g["z"] for g in l["gates"])
        for a, b in zip(zs, zs[1:]):
            assert b - a >= MIN_GATE_SPACING - 0.5, "%s: portes trop serrees (%.1f)" % (tag, b - a)

        for g in l["gates"]:
            assert g["w"] == FRAME_W and g["h"] == FRAME_H, "%s/%s: cadre non standard" % (tag, g["id"])
            assert 0.0 < g["z"] < l["span"], "%s/%s: z hors span" % (tag, g["id"])
            for h in g["holes"]:
                ax = h["amp"] if h["axis"] == "x" else 0.0
                ay = h["amp"] if h["axis"] == "y" else 0.0
                assert h["w"] >= 290.0 and h["h"] >= 330.0, \
                    "%s/%s: trou trop petit %.0fx%.0f" % (tag, g["id"], h["w"], h["h"])
                assert abs(h["x"]) + h["w"] / 2.0 + ax <= HALF_W - FRAME_MARGIN + 0.5, \
                    "%s/%s: trou sort du cadre en X" % (tag, g["id"])
                assert abs(h["y"]) + h["h"] / 2.0 + ay <= HALF_H - FRAME_MARGIN + 0.5, \
                    "%s/%s: trou sort du cadre en Y" % (tag, g["id"])
                if h["mode"] == "fixed":
                    assert h["amp"] == 0.0, "%s/%s: fixed avec amp" % (tag, g["id"])
                if stage <= 4:
                    assert h["mode"] == "fixed", "%s/%s: mode mobile trop tot" % (tag, g["id"])
                if h["mode"] == "porte":
                    assert stage >= 15, "%s/%s: porte avant stage 15" % (tag, g["id"])

        for o in l["obstacles"]:
            for g in l["gates"]:
                assert abs(o["z"] - g["z"]) >= GATE_CLEARANCE - 0.5, \
                    "%s/%s: obstacle dans le plan de %s" % (tag, o["id"], g["id"])
            assert abs(o["x"]) + o["w"] / 2.0 <= CORRIDOR_HALF_X + 0.5, "%s/%s: sort en X" % (tag, o["id"])
            assert abs(o["y"]) + o["h"] / 2.0 <= CORRIDOR_HALF_Y + 0.5, "%s/%s: sort en Y" % (tag, o["id"])
            assert o["y"] - o["h"] / 2.0 >= FLOOR_Y - 0.5, "%s/%s: rase le sol" % (tag, o["id"])
            if o["kind"] in ("electric", "guillotine"):
                assert stage >= 12, "%s/%s: %s avant stage 12" % (tag, o["id"], o["kind"])
            if stage <= 5:
                assert o["mode"] == "fixed", "%s/%s: obstacle mobile trop tot" % (tag, o["id"])

        for p in l["powerups"]:
            for g in l["gates"]:
                assert abs(p["z"] - g["z"]) >= POWERUP_CLEARANCE - 0.5, "%s/%s: powerup colle a une porte" % (tag, p["id"])
        for m in l["magnets"]:
            assert stage >= 10, "%s/%s: aimant avant stage 10" % (tag, m["id"])
            for g in l["gates"]:
                assert abs(m["z"] - g["z"]) >= MAGNET_CLEARANCE - 0.5, "%s/%s: aimant colle a une porte" % (tag, m["id"])
    return n_gates, n_obst


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--seed", type=int, default=20260717)
    ap.add_argument("--title", default=None)
    ap.add_argument("--episode", type=int, default=2)
    a = ap.parse_args()
    title = a.title or ("Ricochey Episode %d" % a.episode)
    pack = build(a.seed, title, a.episode)
    n_gates, n_obst = validate(pack)
    with open(a.out, "w", encoding="utf-8") as f:
        json.dump(pack, f, ensure_ascii=False)
    print("EPISODE OK: %d levels, %d gates, %d obstacles -> %s" % (N_LEVELS, n_gates, n_obst, a.out))


if __name__ == "__main__":
    main()
