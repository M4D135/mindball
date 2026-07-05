## Level.gd — PORT de src/core/level.ts. Génération DÉTERMINISTE des stages.
## Règle d'or du port : chaque appel `r()` du TS = un `rng.next()` ici, MÊME ORDRE, et chaque
## court-circuit JS (`&&`, ternaires conditionnels) est répliqué — sinon la RNG se décale et tous
## les niveaux divergent. Vérifié bit-pour-bit contre le TS par tests/test_level.gd (level_ref.json).
##
## Les éléments (gate/obstacle/powerup/magnet) sont des Dictionary : un champ "undefined" du TS est
## représenté par la valeur `null` (équivaut à une clé absente côté JSON.stringify).
class_name Level
extends RefCounted

const RNG := preload("res://core/rng.gd")
const C := preload("res://core/constants.gd")

## Vitesses de PORTES (period en s) — du lent au super rapide (DOOR_PERIODS du TS).
const DOOR_PERIODS := [4.2, 3.0, 2.1, 1.4, 0.95]
## Flottants tirés au sort dans le tunnel (POWER_KINDS du TS : bonus + 2 malus).
const POWER_KINDS := ["life", "bigger", "twin", "pierce", "shield", "x2", "fast", "fog"]
## Bonus qu'une brique DORÉE peut lâcher (GOOD_DROPS du TS : que du bénéfique).
const GOOD_DROPS := ["life", "bigger", "glue", "slow", "multi", "twin", "pierce", "shield", "x2"]
## Thèmes de passage (PASSAGE_THEMES du TS).
const PASSAGE_THEMES := ["disco", "ice", "casino", "inferno", "storm", "void"]

# ---------------------------------------------------------------------------
# Helpers déterministes (sans RNG)
# ---------------------------------------------------------------------------

## Salle de boss tous les 10 niveaux ; MASTER tous les 100.
static func is_boss_stage(s: int) -> bool:
	return (s + 1) % 10 == 0

## Stage-défi tous les 4 (gauntlet/breaker/boss-bloc).
static func is_challenge_stage(s: int) -> bool:
	return s % 4 == 3

## NIVEAU MORPH (tous les 20) : index de forme imposé (1=rond 2=losange 3=triangle 5=hexa) ou -1.
## `stage` 1-based. Port de morphShapeOf.
static func morph_shape_of(stage: int) -> int:
	if stage <= 0 or stage % 20 != 0:
		return -1
	return [1, 2, 3, 5][(stage / 20 - 1) % 4]

## PASSAGE THÉMÉ (tous les 5, hors boss/morph) : thème ou null. `stage` 1-based. Port de passageThemeOf.
static func passage_theme_of(stage: int):
	if stage <= 0 or stage % 5 != 0 or stage % 10 == 0 or stage % 20 == 0:
		return null
	# Stages qualifiants = 5,15,25,… (≡5 mod 10) → ordinal=(stage-5)/10 incrémente de 1 à chaque
	# passage → TOUS les thèmes défilent (fix codex : floor(stage/5) ne tombait que sur des index
	# pairs → ice/inferno/void inatteignables). Rotation : disco,ice,casino,inferno,storm,void.
	return PASSAGE_THEMES[((stage - 5) / 10) % PASSAGE_THEMES.size()]

## Construit un MUR DE BRIQUES forçant (grille + gate bloquant derrière). Port de addBrickWall.
## CONSOMME r() par brique : 1 appel pour le test 0.18, +1 pour l'index si lâché (court-circuit `and`).
static func _add_brick_wall(obstacles: Array, gates: Array, cz: float, cols: int, rows: int, gid: int, hpEach: int, rng, hw_world: float, hh_world: float, drops := true) -> void:
	var bw := (2.0 * hw_world * 0.92) / cols
	var bh := (2.0 * hh_world * 0.9) / rows
	for cx in range(cols):
		for cy in range(rows):
			var _dr = null
			if drops and rng.next() < 0.18:
				_dr = GOOD_DROPS[int(rng.next() * GOOD_DROPS.size())]
			obstacles.append(_obs({
				"z": cz, "x": (cx - (cols - 1) / 2.0) * bw, "y": (cy - (rows - 1) / 2.0) * bh,
				"w": bw - 8.0, "h": bh - 8.0, "hp": hpEach, "kind": "brick", "oshape": 0,
				"wallGroup": gid, "drops": _dr,
			}))
	gates.append(_gate({
		"z": cz + 100, "holeX": 0.0, "holeY": 0.0, "holeW": 2.0, "holeH": 2.0, "opaque": true,
		"brickWall": gid, "brickTotal": cols * rows,
	}))

## Matériau (0-4) déterministe d'un mur d'après son z (bruit de rebond). Port de matOf.
## NB: en JS `* 2654435761 >>> 0` reste exact tant que le produit < 2^53 (vrai pour tout z sensé).
static func mat_of(z: float) -> int:
	var p := (int(abs(round(z))) >> 6) * 2654435761
	return (p & 0xFFFFFFFF) % 5

## Ouverture EFFECTIVE (centre + demi-tailles) au temps t : anime iris/slide/grow. Port de gateGap.
static func gate_gap(g: Dictionary, t: float, dims: Dictionary = {}) -> Dictionary:
	var x: float = g["holeX"]
	var y: float = g["holeY"]
	var hw: float = g["holeW"] / 2.0
	var hh: float = g["holeH"] / 2.0
	var kind = g.get("kind")
	var axis = g.get("axis")
	var period: float = g["period"] if g.get("period") != null else 0.0
	var phase: float = g["phase"] if g.get("phase") != null else 0.0
	var amp: float = g["amp"] if g.get("amp") != null else 0.0
	var HW: float = dims.get("HALF_W", C.HALF_W)
	var HH: float = dims.get("HALF_H", C.HALF_H)
	# VITESSE VARIABLE par gate (dérivée des params → déterministe, golden-safe) : portes rapides/lentes.
	# PLAFONNÉE : au-delà de ~2400 u/s le trou bouge de plus d'un rayon de balle entre 2 frames → la balle
	# semble TRAVERSER le plein (artefact rendu/collision). On garde du mouvement mais sans téléportation.
	var spd: float = 0.5 + 0.7 * fmod(absf(x) * 0.0137 + absf(y) * 0.0091 + phase * 0.19, 1.0)
	var w: float = spd * (2.0 * PI / (period if period != 0.0 else 3.0))
	if kind == "iris":
		var u := 0.5 + 0.5 * sin(w * t + phase)
		var f := 0.08 + 0.92 * u            # PORTE D'ASCENSEUR : s'ouvre / se ferme franchement
		if axis == "y": hh *= f
		else: hw *= f
	elif kind == "slide":
		var o := amp * 1.0 * sin(w * t + phase)   # amplitude réduite (1.6→1.0) : reste dans le couloir + plus lent
		if axis == "y": y += o
		else: x += o
	elif kind == "grow":
		var u := 0.5 + 0.5 * sin(w * t + phase)
		hw *= 1.0 - 0.62 * u
		hh *= 1.0 - 0.62 * u
	# Ouverture statique flottante : étendue au bord le plus proche (puis DÉRIVE mobile, cf plus bas).
	var gl: float = (x - hw) + HW
	var gr: float = HW - (x + hw)
	var gt: float = (y - hh) + HH
	var gb: float = HH - (y + hh)
	# (on NE touche PAS aux fenêtres dynamiques iris/slide/grow — variables/mobiles = voulues par David)
	var dynamic_win: bool = kind == "iris" or kind == "slide" or kind == "grow"
	if not dynamic_win and gl > 2.0 and gr > 2.0 and gt > 2.0 and gb > 2.0:
		var mn: float = minf(minf(gl, gr), minf(gt, gb))
		if mn == gl:
			var r0: float = x + hw; x = (-HW + r0) * 0.5; hw = (r0 + HW) * 0.5
		elif mn == gr:
			var l0: float = x - hw; x = (l0 + HW) * 0.5; hw = (HW - l0) * 0.5
		elif mn == gt:
			var b0: float = y + hh; y = (-HH + b0) * 0.5; hh = (b0 + HH) * 0.5
		else:
			var t0: float = y - hh; y = (t0 + HH) * 0.5; hh = (HH - t0) * 0.5
	return {"x": x, "y": y, "hw": hw, "hh": hh}

## Liste des OUVERTURES courantes d'un mur au temps t (chacune {x,y,hw,hh}).
## - mur MULTI-OUVERTURES (éditeur) : g["holes"] = liste {x,y,w,h,kind,axis,period,phase,amp} → 1 ouverture / entrée.
## - mur legacy/procédural (1 fenêtre) : [gate_gap(g,t)] (avec l'extension au bord = no-coast).
## SOURCE DE VÉRITÉ UNIQUE : le rendu (main3d._gate3d) ET la collision (game._gate_hit_candidate) en dérivent
## → la balle passe PILE là où le mur montre une ouverture (jamais de traversée du plein).
static func gate_openings(g: Dictionary, t: float, dims: Dictionary = {}) -> Array:
	var holes = g.get("holes")
	if holes != null and typeof(holes) == TYPE_ARRAY:
		# champ `holes` présent (même VIDE = mur PLEIN, aucune ouverture) → source de vérité
		var HW: float = dims.get("HALF_W", C.HALF_W)
		var HH: float = dims.get("HALF_H", C.HALF_H)
		var out: Array = []
		for h in holes:
			out.append(_opening_rect(h, t, HW, HH))
		return out
	return [gate_gap(g, t, dims)]

## Rectangle d'UNE ouverture au temps t (applique son mode dynamique). PAS d'extension au bord :
## l'ouverture reste EXACTEMENT où l'éditeur l'a placée (milieu inclus). kind: hole(fixe)/iris/slide/grow.
static func _opening_rect(h: Dictionary, t: float, HW: float, HH: float) -> Dictionary:
	var x: float = h["x"]
	var y: float = h["y"]
	var hw: float = float(h["w"]) / 2.0
	var hh: float = float(h["h"]) / 2.0
	var kind = h.get("kind")
	var axis = h.get("axis")
	var period: float = h["period"] if h.get("period") != null else 0.0
	var phase: float = h["phase"] if h.get("phase") != null else 0.0
	var amp: float = h["amp"] if h.get("amp") != null else 0.0
	# période EXACTE : cette fonction ne sert QUE les murs d'ÉDITEUR → la vitesse réglée par l'auteur
	# est respectée (l'ancien facteur pseudo-aléatoire dérivé de x/y la rendait imprévisible).
	var w: float = 2.0 * PI / (period if period != 0.0 else 3.0)
	if kind == "iris":
		var u := 0.5 + 0.5 * sin(w * t + phase)
		var f := 0.08 + 0.92 * u
		if axis == "y": hh *= f
		else: hw *= f
	elif kind == "slide":
		var o := amp * sin(w * t + phase)
		if axis == "y": y += o
		else: x += o
	elif kind == "grow":
		var u := 0.5 + 0.5 * sin(w * t + phase)
		hw *= 1.0 - 0.62 * u
		hh *= 1.0 - 0.62 * u
	elif kind == "door":
		# PORTE CYCLIQUE réglable : OUVERT open_t s → se ferme (trans_t) → FERMÉ close_t s → se rouvre.
		# phase = décalage (s) ; axis = SENS de fermeture (x = latérale, y = verticale). f=0 = vraiment
		# fermée (demi-taille nulle → aucune balle ne passe, le plein reprend cet endroit).
		var open_t: float = maxf(0.1, float(h.get("open_t", 2.0)))
		var close_t: float = maxf(0.1, float(h.get("close_t", 1.5)))
		var trans_t: float = maxf(0.05, float(h.get("trans_t", 0.5)))
		var cycle := open_t + trans_t + close_t + trans_t
		var ct := fmod(t + phase, cycle)
		if ct < 0.0:
			ct += cycle
		var f2 := 1.0
		if ct < open_t:
			f2 = 1.0                                            # plateau OUVERT
		elif ct < open_t + trans_t:
			f2 = 1.0 - (ct - open_t) / trans_t                  # se FERME
		elif ct < open_t + trans_t + close_t:
			f2 = 0.0                                            # plateau FERMÉ
		else:
			f2 = (ct - open_t - trans_t - close_t) / trans_t    # se ROUVRE
		f2 = smoothstep(0.0, 1.0, f2)                           # transitions douces
		if axis == "y": hh *= f2
		else: hw *= f2
	return {"x": x, "y": y, "hw": hw, "hh": hh, "shape": String(h.get("shape", "rect")), "rot": float(h.get("rot", 0.0))}

## Centre d'un obstacle mobile au temps t. Port de obstacleCenter.
static func obstacle_center(o: Dictionary, t: float) -> Dictionary:
	# VA-ET-VIENT A→B (éditeur) : trajet linéaire (x,y)→(x2,y2), pauses aux extrémités, boucle —
	# les « portes/ascenseurs » du Light Corridor original. Clé x2 absente du procédural → golden-safe.
	if o.get("x2") != null:
		var travel: float = maxf(0.1, float(o.get("travel_t", 2.0)))
		var pause: float = maxf(0.0, float(o.get("pause_t", 0.5)))
		var cycle: float = 2.0 * (travel + pause)
		var ct: float = fmod(t + _num(o.get("phase"), 0.0), cycle)
		if ct < 0.0:
			ct += cycle
		var k := 0.0
		if ct < travel:
			k = ct / travel                              # aller A→B
		elif ct < travel + pause:
			k = 1.0                                      # pause en B
		elif ct < travel + pause + travel:
			k = 1.0 - (ct - travel - pause) / travel     # retour B→A
		k = smoothstep(0.0, 1.0, k)                      # départs/arrêts doux (ascenseur)
		return {"x": lerpf(float(o["x"]), float(o["x2"]), k), "y": lerpf(float(o["y"]), float(o["y2"]), k)}
	if o.get("axis") == null or o.get("amp") == null or o.get("speed") == null:
		return {"x": o["x"], "y": o["y"]}
	var off: float = float(o["amp"]) * sin(float(o["speed"]) * t + _num(o.get("phase"), 0.0))
	if o["axis"] == "x":
		return {"x": o["x"] + off, "y": o["y"]}
	return {"x": o["x"], "y": o["y"] + off}

static func _num(v, fallback: float = 0.0) -> float:
	if v == null:
		return fallback
	var tv := typeof(v)
	if tv == TYPE_INT or tv == TYPE_FLOAT:
		return float(v)
	return fallback

## Obstacle clignotant actif ? Port de obstacleActive.
static func obstacle_active(o: Dictionary, t: float) -> bool:
	if o.get("blinkSpeed") == null:
		return true
	return sin(o["blinkSpeed"] * t) > 0.0

## Ambiance lumineuse d'une section (déterministe par seed). Port de stageLight.
static func stage_light(s: int, seed: int) -> String:
	var h := ((seed ^ RNG.imul(s + 1, 2246822519)) & 0xFFFFFFFF) % 100
	if s >= 4 and h >= 88: return "disco"
	if s >= 6 and h < 12: return "strobe"
	if h < 28: return "dark"
	if h < 42: return "pulse"
	return "normal"

# ---------------------------------------------------------------------------
# Normaliseurs : remplissent tous les champs (null/false par défaut) → fingerprint stable
# ---------------------------------------------------------------------------

static func _gate(p: Dictionary) -> Dictionary:
	var d := {"z": 0.0, "holeX": 0.0, "holeY": 0.0, "holeW": 0.0, "holeH": 0.0,
		"opaque": false, "bossWall": false, "kind": null, "axis": null,
		"period": null, "phase": null, "amp": null, "holeShape": null, "label": null, "mat": null}
	for k in p: d[k] = p[k]
	return d

static func _obs(p: Dictionary) -> Dictionary:
	var d := {"z": 0.0, "x": 0.0, "y": 0.0, "w": 0.0, "h": 0.0, "axis": null, "amp": null,
		"speed": null, "phase": null, "blinkSpeed": null, "electric": false, "track": false,
		"hp": null, "broken": false, "kind": null, "oshape": null, "drops": null, "boss": null, "hp0": null}
	for k in p: d[k] = p[k]
	return d

static func _pow(p: Dictionary) -> Dictionary:
	var d := {"z": 0.0, "x": 0.0, "y": 0.0, "kind": null, "taken": false}
	for k in p: d[k] = p[k]
	return d

# ---------------------------------------------------------------------------
# Génération d'une SECTION (stage) — port 1:1 de genChunk(s, seed)
# ---------------------------------------------------------------------------

## LEVEL DESIGN : décale un obstacle NON cassable hors du TROU du gate suivant (dans la partie pleine)
## → plus de spot où le trou est bouché (infranchissable / triche forcée). Déterministe (pas de RNG).
static func _nudge_out_of_hole(o, gates, HW, HH) -> void:
	var oz: float = float(o["z"])
	var gz: float = INF
	var gg = null
	for w in gates:
		if w.get("bossWall") or w.get("brickWall") != null:
			continue
		var wz: float = float(w["z"])
		if wz > oz and wz - oz < 900.0 and wz < gz:
			gz = wz; gg = w
	if gg == null:
		return
	var hx: float = float(gg.get("holeX", 0.0))
	var hy: float = float(gg.get("holeY", 0.0))
	var hhw: float = float(gg.get("holeW", 0.0)) / 2.0
	var hhh: float = float(gg.get("holeH", 0.0)) / 2.0
	var ox: float = float(o["x"])
	var oy: float = float(o["y"])
	var ofw: float = float(o["w"]) / 2.0 + C.BALL_R
	var ofh: float = float(o["h"]) / 2.0 + C.BALL_R
	if absf(ox - hx) >= hhw + ofw or absf(oy - hy) >= hhh + ofh:
		return
	if hhw < float(HW) * 0.95:
		var rX: float = hx + hhw + ofw + 6.0
		var lX: float = hx - hhw - ofw - 6.0
		if (float(HW) - ofw) - rX >= lX - (-float(HW) + ofw):
			o["x"] = minf(rX, float(HW) - ofw)
		else:
			o["x"] = maxf(lX, -float(HW) + ofw)
		o["axis"] = null; o["amp"] = null; o["speed"] = null
	elif hhh < float(HH) * 0.95:
		var tY: float = hy + hhh + ofh + 6.0
		var bY: float = hy - hhh - ofh - 6.0
		if (float(HH) - ofh) - tY >= bY - (-float(HH) + ofh):
			o["y"] = minf(tY, float(HH) - ofh)
		else:
			o["y"] = maxf(bY, -float(HH) + ofh)
		o["axis"] = null; o["amp"] = null; o["speed"] = null

static func gen_chunk(s: int, seed: int = 0, dims: Dictionary = {}) -> Dictionary:
	var rng: RNG = RNG.new((RNG.imul(s + 1, 1013904223) ^ seed) & 0xFFFFFFFF)
	var rand := func(a, b): return a + rng.next() * (b - a)
	var base := s * C.STAGE_SPAN
	var HW: int = int(dims.get("HALF_W", C.HALF_W_PORTRAIT))
	var HH: int = int(dims.get("HALF_H", C.HALF_H_PORTRAIT))

	var tutorial := s == 0
	var easy := s <= 2
	var ramp := clampf((s - 3) / 5.0, 0.0, 1.0)
	var stage := s + 1
	var F := {"slide": 3, "iris": 5, "grow": 8, "bumper": 30, "hole": 40, "guillo": 50, "magnet": 60, "electric": 70}
	var has_f := func(at): return stage >= at

	var nGates := 3 if tutorial else (7 if easy else int(min(11, 8 + s / 6)))   # densité réduite aux stages élevés
	var holeW := 500.0 if tutorial else (360.0 if easy else maxf(224.0, round(330.0 - ramp * 90.0 - max(0, s - 8) * 1.4)))
	var holeH := 360.0 if tutorial else (280.0 if easy else maxf(188.0, round(270.0 - ramp * 70.0 - max(0, s - 8) * 1.2)))
	var eccX := 0.25 + ramp * 0.35
	var eccY := 0.24 + ramp * 0.31
	var limX := HW - holeW / 2.0 - 8.0
	var limY := HH - holeH / 2.0 - 8.0
	var gates := []
	var sgnX := 1 if rng.next() < 0.5 else -1
	var sgnY := 1 if rng.next() < 0.5 else -1

	for g in range(nGates):
		sgnX = -sgnX
		sgnY = -sgnY
		var hx: float
		var hy: float
		if tutorial:
			hx = -30.0 + rng.next() * 60.0
			hy = -30.0 + rng.next() * 60.0
		elif easy:
			hx = sgnX * limX * (0.12 + 0.18 * rng.next())
			hy = sgnY * limY * (0.12 + 0.18 * rng.next())
		else:
			hx = sgnX * limX * (eccX * (0.5 + 0.5 * rng.next()))
			hy = sgnY * limY * (eccY * (0.5 + 0.5 * rng.next()))
		var hw := holeW
		var hh := holeH
		var kind = "hole"
		var axis = null
		var period = null
		var phase = null
		var amp = null
		var opaque := false
		if not tutorial and not easy:
			opaque = rng.next() < 0.4
		if not tutorial and not easy:
			var bag := ["edge", "edge", "edge", "corner", "corner"]
			if has_f.call(F["slide"]):
				bag.append("slide"); bag.append("slide")
			if has_f.call(F["iris"]):
				bag.append("iris"); bag.append("iris")
			if has_f.call(F["grow"]):
				bag.append("grow")
			if has_f.call(F["hole"]):
				bag.append("hole")
			kind = bag[int(rng.next() * bag.size())]
			if kind == "edge":
				# CONSOMME r() DANS LE MÊME ORDRE QUE LE TS : side d'abord, puis EF.
				var side := int(rng.next() * 4)
				var horiz := side < 2
				var FRACS := [0.125, 0.25, 0.333, 0.5] if horiz else [0.125, 0.25, 0.333, 0.5, 0.75]
				var maxFrac := 0.5 if easy else (0.5 if stage < 12 else (0.5 if horiz else 0.75))
				var allowed := []
				for fr in FRACS:
					if fr <= maxFrac:
						allowed.append(fr)
				var EF: float = allowed[int(rng.next() * allowed.size())]
				if side == 0:
					hw = 2 * HW * (1 - EF); hh = 2 * HH; hx = HW * EF; hy = 0.0
				elif side == 1:
					hw = 2 * HW * (1 - EF); hh = 2 * HH; hx = -HW * EF; hy = 0.0
				elif side == 2:
					hh = 2 * HH * (1 - EF); hw = 2 * HW; hy = HH * EF; hx = 0.0
				else:
					hh = 2 * HH * (1 - EF); hw = 2 * HW; hy = -HH * EF; hx = 0.0
			elif kind == "corner":
				hw = HW; hh = HH
				hx = sgnX * HW / 2.0; hy = sgnY * HH / 2.0
			elif kind == "slide":
				axis = "x" if rng.next() < 0.5 else "y"
				var sz: float = [0.85, 1.1, 1.45][int(rng.next() * 3)]
				hw = maxf(holeW * sz, 190.0); hh = maxf(holeH * sz, 170.0)
				hx = 0.0; hy = 0.0
				var room := (HW - hw / 2.0 if axis == "x" else HH - hh / 2.0) - 6.0
				amp = maxf(0.0, room) * (0.55 + 0.35 * rng.next())
				period = DOOR_PERIODS[int(rng.next() * DOOR_PERIODS.size())]; phase = rng.next() * PI * 2
			elif kind == "iris":
				axis = "x" if rng.next() < 0.5 else "y"
				var sz: float = [0.9, 1.15, 1.45][int(rng.next() * 3)]
				hw = maxf(holeW * sz, 250.0); hh = maxf(holeH * sz, 230.0)
				hx = sgnX * limX * 0.25 * rng.next(); hy = sgnY * limY * 0.25 * rng.next()
				period = DOOR_PERIODS[int(rng.next() * DOOR_PERIODS.size())]; phase = rng.next() * PI * 2
			elif kind == "grow":
				var sz: float = [0.95, 1.2, 1.5][int(rng.next() * 3)]
				hw = maxf(holeW * sz, 210.0); hh = maxf(holeH * sz, 190.0)
				hx = 0.0; hy = 0.0
				period = DOOR_PERIODS[int(rng.next() * DOOR_PERIODS.size())]; phase = rng.next() * PI * 2
			elif kind == "hole":
				var hs: float = [0.8, 1.1, 1.5, 2.0][int(rng.next() * 4)]
				hw = maxf(holeW * hs, 130.0); hh = maxf(holeH * hs, 130.0)
		# VARIER LA HAUTEUR de la fenêtre (sinon toujours centrée) : décalage vertical déterministe par gate
		# pour grow / hole / slide-horizontal (qui étaient à holeY=0). Certaines hautes, basses, centrées.
		if kind == "grow" or kind == "hole" or (kind == "slide" and axis == "x"):
			hy = sin(float(g) * 2.3 + float(s) * 1.1) * maxf(0.0, float(HH) - hh / 2.0 - 20.0) * 0.85   # sin, PAS de RNG
		# MUR-BANNIÈRE « STAGE N » : 1er mur forcé en demi-mur ancré au bord HAUT (sans toucher la RNG).
		if g == 0 and not tutorial:
			kind = "edge"; axis = null; period = null; phase = null; amp = null
			var BF := 0.42
			hh = 2 * HH * (1 - BF); hw = 2 * HW; hy = HH * BF; hx = 0.0
		# Espacement varié : jitter DÉTERMINISTE (sinus de l'index), pas de RNG.
		var slot: float = float(C.STAGE_SPAN) / (nGates + 1)
		var jit: float = 0.0 if tutorial else slot * 0.3 * sin(g * 1.7 + s)
		var holeShape: int = 0  # RECTANGULAIRE par défaut (David : tout ou rien) — seul le MORPH change tout
		var label = ("STAGE %d" % (s + 1)) if g == 0 else null
		gates.append(_gate({
			"z": base + slot * (g + 1) + jit,
			"holeX": hx, "holeY": hy, "holeW": hw, "holeH": hh,
			"opaque": opaque, "kind": kind, "axis": axis, "period": period, "phase": phase, "amp": amp,
			"holeShape": holeShape, "label": label,
		}))

	# ANTI-COAST : ~1 mur sur 2 (hors bannière/boss) → ouverture décalée hors centre. Déterministe.
	for i in range(gates.size()):
		var w = gates[i]
		if w.get("label") != null or w.get("bossWall") or i % 2 == 0:
			continue
		var BF := 0.58
		var side := (i + s) % 4
		w["kind"] = "edge"; w["axis"] = null; w["period"] = null; w["phase"] = null; w["amp"] = null; w["holeShape"] = 0
		if side == 0:
			w["holeW"] = 2 * HW * (1 - BF); w["holeH"] = 2 * HH; w["holeX"] = HW * BF; w["holeY"] = 0.0
		elif side == 1:
			w["holeW"] = 2 * HW * (1 - BF); w["holeH"] = 2 * HH; w["holeX"] = -HW * BF; w["holeY"] = 0.0
		elif side == 2:
			w["holeH"] = 2 * HH * (1 - BF); w["holeW"] = 2 * HW; w["holeY"] = HH * BF; w["holeX"] = 0.0
		else:
			w["holeH"] = 2 * HH * (1 - BF); w["holeW"] = 2 * HW; w["holeY"] = -HH * BF; w["holeX"] = 0.0

	# GRAPPES DE DENSITÉ (David « trop de couloirs vides, densifie !! ») : demi-murs (bord opposé)
	# ~520 u après des murs intérieurs → enchaînements serrés. 2-3 grappes, tous les stages. Déterministe.
	if not tutorial:
		var interiors := []
		for w in gates:
			if w.get("label") == null and not w.get("bossWall") and w.get("brickWall") == null:
				interiors.append(w)
		var nClusters := 2 if easy else 3
		for ci in range(min(nClusters, interiors.size())):
			var anchor = interiors[(ci * 2) % interiors.size()]
			var dside := (s + ci) % 4
			var dEF := 0.5
			var dhx := 0.0
			var dhy := 0.0
			var dhw := 2.0 * HW
			var dhh := 2.0 * HH
			if dside == 0:
				dhw = 2 * HW * (1 - dEF); dhx = HW * dEF
			elif dside == 1:
				dhw = 2 * HW * (1 - dEF); dhx = -HW * dEF
			elif dside == 2:
				dhh = 2 * HH * (1 - dEF); dhy = HH * dEF
			else:
				dhh = 2 * HH * (1 - dEF); dhy = -HH * dEF
			gates.append(_gate({"z": anchor["z"] + 520, "holeX": dhx, "holeY": dhy, "holeW": dhw, "holeH": dhh, "kind": "edge", "holeShape": 0}))

	# -- Obstacles : GROS blocs ancrés à un mur, espacés. Mobiles/électriques/pièges par paliers. --
	var nObs := 0 if tutorial else int(min(22, 5 + s / 2))   # DENSIFIÉ (avant min(14, 3+s/3)) : plus d'obstacles/stage
	var obstacles := []
	var rspeed := func(): return [0.5, 1.0, 1.8, 3.0, 4.6][int(rng.next() * 5)]
	var anchored := func(side, w, h, slide):
		if side < 2:
			var x = (-HW + w / 2.0) if side == 0 else (HW - w / 2.0)
			var room = maxf(0.0, HH - h / 2.0 - 8.0)
			if slide:
				return {"x": x, "y": 0.0, "axis": "y", "amp": room * (0.45 + 0.4 * rng.next())}
			return {"x": x, "y": rand.call(-1, 1) * room, "axis": null, "amp": null}
		else:
			var y = (-HH + h / 2.0) if side == 2 else (HH - h / 2.0)
			var room = maxf(0.0, HW - w / 2.0 - 8.0)
			if slide:
				return {"x": 0.0, "y": y, "axis": "x", "amp": room * (0.45 + 0.4 * rng.next())}
			return {"x": rand.call(-1, 1) * room, "y": y, "axis": null, "amp": null}

	for o in range(nObs):
		var z: float = base + float(C.STAGE_SPAN) * ((o + 0.5) / (nObs + 1)) + rand.call(-100, 100)
		var types := ["block", "block", "block"]
		if has_f.call(F["bumper"]): types.append("bumper")
		if has_f.call(F["guillo"]): types.append("guillotine")
		if has_f.call(F["electric"]): types.append("electric")
		var otype = types[int(rng.next() * types.size())]
		if otype == "guillotine":
			var vert := rng.next() < 0.5
			if vert:
				var _a := (HW - 30) * (0.7 + 0.25 * rng.next())
				var _s: float = 1.6 + rspeed.call() * 0.6
				var _p := rng.next() * PI * 2
				obstacles.append(_obs({"z": z, "w": 46.0, "h": 2 * HH, "kind": "guillotine", "axis": "x", "amp": _a, "speed": _s, "phase": _p}))
			else:
				var _a := (HH - 30) * (0.7 + 0.25 * rng.next())
				var _s: float = 1.6 + rspeed.call() * 0.6
				var _p := rng.next() * PI * 2
				obstacles.append(_obs({"z": z, "w": 2 * HW, "h": 46.0, "kind": "guillotine", "axis": "y", "amp": _a, "speed": _s, "phase": _p}))
		elif otype == "electric":
			var _bs := 1.8 + rng.next() * 1.4
			var _a := (HH - 70) * (0.55 + 0.2 * rng.next())
			var _s := 0.6 + rng.next() * 1.4
			var _p := rng.next() * PI * 2
			obstacles.append(_obs({"z": z, "w": 2 * HW, "h": 56.0, "blinkSpeed": _bs, "electric": true, "axis": "y", "amp": _a, "speed": _s, "phase": _p}))
		elif otype == "bumper":
			var side := int(rng.next() * 4)
			var d := 160 + rng.next() * 110
			var slide := rng.next() < 0.6
			var a = anchored.call(side, d, d, slide)
			var _spd = rspeed.call() if a.get("axis") != null else null
			var _p := rng.next() * PI * 2
			obstacles.append(_obs({"z": z, "x": a["x"], "y": a["y"], "w": d, "h": d, "kind": "bumper", "axis": a["axis"], "amp": a["amp"], "speed": _spd, "phase": _p}))
		else:
			var side := int(rng.next() * 4)
			var w := 210 + rng.next() * 190
			var h := 210 + rng.next() * 190
			var slide := false
			if stage >= 4:
				slide = rng.next() < 0.45
			var a = anchored.call(side, w, h, slide)
			var breakable := rng.next() < 0.55
			var _spd = rspeed.call() if a.get("axis") != null else null
			var _p := rng.next() * PI * 2
			var _drops = null
			if breakable:
				if rng.next() < 0.22:
					_drops = GOOD_DROPS[int(rng.next() * GOOD_DROPS.size())]
			obstacles.append(_obs({"z": z, "x": a["x"], "y": a["y"], "w": w, "h": h, "axis": a["axis"], "amp": a["amp"],
				"speed": _spd, "phase": _p, "hp": (3 if breakable else null), "kind": ("brick" if breakable else null),
				"oshape": 0, "drops": _drops}))

	# Dégage l'approche de chaque mur : retire les obstacles trop proches en z (déterministe).
	for i in range(obstacles.size() - 1, -1, -1):
		var oz = obstacles[i]["z"]
		var near := false
		for gt in gates:
			if gt.get("bossWall"):
				continue
			if abs(gt["z"] - oz) < 230:
				near = true
				break
		if near:
			obstacles.remove_at(i)

	# -- Stage-défi tous les 4 : gauntlet / breaker / boss-bloc --
	if is_challenge_stage(s) and not is_boss_stage(s):
		var arch := (s / 4) % 3
		var cz := base + float(C.STAGE_SPAN) * 0.5
		if arch == 0:
			var gh := clampf((s - 3) / 16.0, 0.0, 1.0)
			var spacing := 460 - gh * 160
			var gEcc := 0.45 + gh * 0.35
			for k in range(3):
				gates.append(_gate({
					"z": cz - spacing + k * spacing,
					"holeX": (1 if k % 2 else -1) * limX * gEcc,
					"holeY": (-1 if k % 2 else 1) * limY * (gEcc * 0.7),
					"holeW": holeW, "holeH": holeH,
				}))
		elif arch == 1:
			# BREAKER : VRAI MUR DE BRIQUES forçant (gate bloquant derrière, ~45 % à casser).
			_add_brick_wall(obstacles, gates, cz, 7, 4, int(round(cz)), 1 + (1 if s > 40 else 0), rng, HW, HH)
		else:
			obstacles.append(_obs({"z": cz, "x": 0.0, "y": 0.0, "w": 360.0, "h": 300.0,
				"axis": "x", "amp": 170.0, "speed": 1.1, "phase": 0.0, "hp": 6 + s / 8}))

	# -- SALLE DE BOSS tous les 10 niveaux (MASTER tous les 100). Aucune RNG ici. --
	var bossHelp = null
	if is_boss_stage(s):
		var master := (s + 1) % 100 == 0
		var bossNum := (s + 1) / 10
		var btype := 6 if master else ((((bossNum - 1) % 6) + 6) % 6)
		obstacles.resize(min(obstacles.size(), 1))
		var sz := 1.45 if master else 1.0
		var bhp := 10 if master else 6
		obstacles.append(_obs({
			"z": base + float(C.STAGE_SPAN) * 0.6, "x": 0.0, "y": 0.0, "w": 320 * sz, "h": 250 * sz,
			"axis": "x", "amp": 24 + bossNum, "speed": 0.5 + bossNum * 0.01, "phase": 0.0,
			"hp": bhp, "hp0": bhp, "boss": btype,
		}))
		gates.append(_gate({"z": base + float(C.STAGE_SPAN) * 0.6 + 90, "holeX": 0.0, "holeY": 0.0,
			"holeW": 2.0, "holeH": 2.0, "opaque": true, "bossWall": true}))
		var BOSS_HELP := ["multi", "multi", "twin", "bigger", "multi", "glue"]
		bossHelp = {"z": base + float(C.STAGE_SPAN) * 0.5, "x": 0.0, "y": 0.0, "kind": BOSS_HELP[bossNum % BOSS_HELP.size()], "taken": false}

	# Tri par z STABLE (V8 sort est stable ; on reproduit avec un tiebreak sur l'index d'origine).
	var order := []
	for i in range(gates.size()):
		order.append(i)
	order.sort_custom(func(i, j):
		if gates[i]["z"] == gates[j]["z"]:
			return i < j
		return gates[i]["z"] < gates[j]["z"])
	var sorted_gates := []
	for i in order:
		sorted_gates.append(gates[i])
	# DÉDOUBLONNAGE : jamais deux murs NORMAUX à moins de MIN_GATE_GAP l'un de l'autre. Sinon leurs trous
	# (souvent non superposés, ex. corner + edge) imposent d'être dans les 2 à la fois = PASSAGE IMPOSSIBLE
	# (le « bug du stage 23 »). On garde le 1er, on jette les trop proches. Les murs spéciaux (boss/briques)
	# sont conservés. → plus besoin de hack collision/rendu, le mur reste plein et bloquant, et c'est jouable.
	var min_gate_gap := 280.0
	var deduped := []
	var last_z := -1.0e9
	for gg in sorted_gates:
		var special: bool = gg.get("bossWall") or gg.get("brickWall") != null
		if special:
			deduped.append(gg)
			last_z = gg["z"]
			continue
		if gg["z"] - last_z < min_gate_gap:
			continue
		deduped.append(gg)
		last_z = gg["z"]
	gates = deduped

	# -- Bonus --
	var nPow := 1 + (1 if s % 3 == 0 else 0)
	var powerups := []
	if bossHelp != null:
		powerups.append(_pow(bossHelp))
	for p in range(nPow):
		var _z := base + float(C.STAGE_SPAN) * (0.3 + 0.5 * rng.next())
		var _x: float = rand.call(-1, 1) * 180
		var _y: float = rand.call(-1, 1) * 150
		var _k = POWER_KINDS[int(rng.next() * POWER_KINDS.size())]
		powerups.append(_pow({"z": _z, "x": _x, "y": _y, "kind": _k, "taken": false}))

	# -- AIMANTS (stage >= 60) : bobines sur les bords qui dévient la bille. --
	var magnets := []
	if has_f.call(F["magnet"]) and not tutorial:
		var nMag := 0
		if rng.next() < 0.45:
			nMag = 0
		elif rng.next() < 0.82:
			nMag = 1
		else:
			nMag = 2
		for m in range(nMag):
			var _z := base + float(C.STAGE_SPAN) * (0.18 + 0.64 * rng.next())
			var _zr := 280 + rng.next() * 240
			var _side := int(rng.next() * 4)
			var _str := 520 + rng.next() * 620
			magnets.append({"z": _z, "zr": _zr, "side": _side, "strength": _str})

	# -- NIVEAU MORPH (tous les 20) : impose UNE forme à tous les trous/obstacles (visuel, pas de RNG). --
	var morph := morph_shape_of(stage)
	if morph >= 0:
		for g in gates:
			if not g.get("bossWall") and g.get("brickWall") == null:
				g["holeShape"] = morph
		for o in obstacles:
			if o.get("boss") == null:
				o["oshape"] = morph

	# -- PASSAGE THÉMÉ (tous les 5, hors boss/morph) : injecte l'obstacle signature. r() ordre exact. --
	var pt = passage_theme_of(stage)
	if pt != null:
		var cz := base + float(C.STAGE_SPAN) * 0.5
		if pt == "disco":
			_add_brick_wall(obstacles, gates, cz, 6, 3, int(round(cz)), 1, rng, HW, HH)
		elif pt == "casino":
			for k in range(4):
				var d := 170 + rng.next() * 80
				var pside := int(rng.next() * 4)
				var pslide := rng.next() < 0.5
				var a = anchored.call(pside, d, d, pslide)
				var _spd = rspeed.call() if a.get("axis") != null else null
				var _p := rng.next() * PI * 2
				obstacles.append(_obs({"z": base + float(C.STAGE_SPAN) * (0.3 + 0.12 * k), "x": a["x"], "y": a["y"], "w": d, "h": d, "kind": "bumper", "axis": a["axis"], "amp": a["amp"], "speed": _spd, "phase": _p}))
		elif pt == "inferno":
			for k in range(2):
				var pvert := rng.next() < 0.5
				var pz := base + float(C.STAGE_SPAN) * (0.35 + 0.3 * k)
				if pvert:
					var _a := (HW - 30) * 0.8
					var _s: float = 1.6 + rspeed.call() * 0.6
					var _ph := rng.next() * PI * 2
					obstacles.append(_obs({"z": pz, "w": 46.0, "h": 2 * HH, "kind": "guillotine", "axis": "x", "amp": _a, "speed": _s, "phase": _ph}))
				else:
					var _a := (HH - 30) * 0.8
					var _s: float = 1.6 + rspeed.call() * 0.6
					var _ph := rng.next() * PI * 2
					obstacles.append(_obs({"z": pz, "w": 2 * HW, "h": 46.0, "kind": "guillotine", "axis": "y", "amp": _a, "speed": _s, "phase": _ph}))
		elif pt == "storm":
			for k in range(2):
				var _bs := 1.8 + rng.next() * 1.4
				var _a := (HH - 70) * 0.6
				var _s := 0.6 + rng.next() * 1.4
				var _ph := rng.next() * PI * 2
				obstacles.append(_obs({"z": base + float(C.STAGE_SPAN) * (0.35 + 0.3 * k), "w": 2 * HW, "h": 56.0, "blinkSpeed": _bs, "electric": true, "axis": "y", "amp": _a, "speed": _s, "phase": _ph}))
		elif pt == "void":
			for k in range(2):
				var _z := base + float(C.STAGE_SPAN) * (0.3 + 0.4 * k)
				var _zr := 300 + rng.next() * 200
				var _side := int(rng.next() * 4)
				var _str := 600 + rng.next() * 500
				magnets.append({"z": _z, "zr": _zr, "side": _side, "strength": _str})
		# "ice" : pas d'obstacle signature.

	# LEVEL DESIGN : aucun obstacle NON cassable ne bouche le trou du gate suivant
	for o in obstacles:
		if o.get("kind") == "brick" or o.get("boss") != null or o.get("electric") or o.get("kind") == "guillotine":
			continue
		_nudge_out_of_hole(o, gates, HW, HH)
	return {"gates": gates, "obstacles": obstacles, "powerups": powerups, "magnets": magnets}

# ===========================================================================
#  MURS MULTI-CARTES (backlog David) — grille de plaques qui apparaissent/disparaissent.
#  Généré via un RNG DÉRIVÉ (n'altère PAS le flux rng.next() de gen_chunk → golden INTACT).
#  Le jeu appelle gen_multi_gates() séparément et les ajoute au champ (derrière un flag).
#  Garantie de jouabilité : à TOUT tick, un "chemin actif" (masque connexe bord-à-bord, validé
#  BFS) est forcé OUVERT → il existe toujours une zone ouverte franchissable.
# ===========================================================================

## Murs multi-cartes d'un stage. Déterministe (RNG dérivé). [] si non éligible.
static func gen_multi_gates(s: int, seed: int, dims: Dictionary = {}) -> Array:
	var stage := s + 1
	if stage < 6 or is_boss_stage(s):
		return []
	var HW: int = int(dims.get("HALF_W", C.HALF_W_PORTRAIT))
	var HH: int = int(dims.get("HALF_H", C.HALF_H_PORTRAIT))
	var mrng := RNG.new((seed ^ RNG.imul(s + 1, 0x9E3779B1) ^ 0x4D2C6DFB) & RNG.M)
	if mrng.next() >= 0.4:   # ~40% des stages éligibles
		return []
	var cols := 4
	var rows := 3
	while cols > 2 and (2.0 * HW) / cols < 2.0 * C.BALL_R + 24.0:
		cols -= 1
	while rows > 2 and (2.0 * HH) / rows < 2.0 * C.BALL_R + 24.0:
		rows -= 1
	var masks := _gen_path_masks(cols, rows, mrng)
	var base := s * C.STAGE_SPAN
	var z := base + C.STAGE_SPAN * (0.35 + 0.3 * mrng.next())
	var g := _gate({
		"z": z, "kind": "multi", "opaque": true,
		"holeX": 0.0, "holeY": 0.0, "holeW": 2.0, "holeH": 2.0,
		"gridCols": cols, "gridRows": rows,
		"periodTicks": 88 + int(mrng.next() * 44.0),
		"openTicks": 48 + int(mrng.next() * 34.0),
		"pathSlotTicks": 300 + int(mrng.next() * 180.0),
		"pathOverlapTicks": 120,
		"pathPhaseTick": int(mrng.next() * 240.0),
		"patternSalt": int(mrng.next() * 1000.0),
		"pathMasks": masks,
	})
	return [g]

## K chemins connexes bord-gauche→bord-droit (marche déterministe), chacun validé BFS.
static func _gen_path_masks(cols: int, rows: int, mrng) -> Array:
	var masks: Array = []
	for _p in range(3):
		var mask := 0
		var row := int(mrng.next() * rows)
		for col in range(cols):
			mask |= 1 << (row * cols + col)
			if col < cols - 1 and mrng.next() < 0.45:
				var nrow := clampi(row + (1 if mrng.next() < 0.5 else -1), 0, rows - 1)
				if nrow != row:
					mask |= 1 << (nrow * cols + col)   # case du virage → reste 4-connexe
					row = nrow
		if not _mask_connects_lr(mask, cols, rows):
			mask = 0
			var rmid := rows / 2
			for c in range(cols):
				mask |= 1 << (rmid * cols + c)
		masks.append(mask)
	return masks

## Le masque relie-t-il le bord GAUCHE au bord DROIT par des cases ouvertes 4-connexes ?
static func _mask_connects_lr(mask: int, cols: int, rows: int) -> bool:
	var stack: Array = []
	var seen := {}
	for r in range(rows):
		if (mask & (1 << (r * cols + 0))) != 0:
			stack.append(Vector2i(0, r)); seen[r * cols] = true
	while not stack.is_empty():
		var cur: Vector2i = stack.pop_back()
		if cur.x == cols - 1:
			return true
		for d: Vector2i in [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1)]:
			var nc := cur.x + d.x
			var nr := cur.y + d.y
			if nc < 0 or nr < 0 or nc >= cols or nr >= rows:
				continue
			var idx := nr * cols + nc
			if (mask & (1 << idx)) != 0 and not seen.has(idx):
				seen[idx] = true
				stack.append(Vector2i(nc, nr))
	return false

## Cellule (col,row) OUVERTE au tick ? Chemin actif forcé ouvert (+ overlap) sinon clignotement de fond.
static func gate_cell_open(g: Dictionary, col: int, row: int, tick: int) -> bool:
	var cols: int = g["gridCols"]
	var rows: int = g["gridRows"]
	if col < 0 or row < 0 or col >= cols or row >= rows:
		return false
	var idx := row * cols + col
	var masks: Array = g["pathMasks"]
	var slotT: int = g["pathSlotTicks"]
	var cycle: int = slotT * masks.size()
	var local: int = ((tick + int(g["pathPhaseTick"])) % cycle + cycle) % cycle
	var slot: int = local / slotT
	var in_slot: int = local % slotT
	if (int(masks[slot]) & (1 << idx)) != 0:
		return true
	if in_slot >= slotT - int(g["pathOverlapTicks"]):
		if (int(masks[(slot + 1) % masks.size()]) & (1 << idx)) != 0:
			return true
	var period: int = g["periodTicks"]
	var phase: int = (int(g["patternSalt"]) + idx * 37 + col * 11 + row * 17) % period
	return ((tick + phase) % period) < int(g["openTicks"])

## La bille (disque rayon r en (x,y)) heurte-t-elle une PLAQUE FERMÉE ? (sinon elle passe)
static func gate_multi_blocks_ball(g: Dictionary, x: float, y: float, tick: int, r: float, dims: Dictionary = {}) -> bool:
	var HW: float = dims.get("HALF_W", C.HALF_W)
	var HH: float = dims.get("HALF_H", C.HALF_H)
	var cols: int = g["gridCols"]
	var rows: int = g["gridRows"]
	var cellW: float = 2.0 * HW / cols
	var cellH: float = 2.0 * HH / rows
	var c0 := int(floor((x - r + HW) / cellW))
	var c1 := int(floor((x + r + HW) / cellW))
	var r0 := int(floor((y - r + HH) / cellH))
	var r1 := int(floor((y + r + HH) / cellH))
	for cc in range(c0, c1 + 1):
		for rr in range(r0, r1 + 1):
			if cc < 0 or rr < 0 or cc >= cols or rr >= rows:
				continue   # hors grille = paroi du tunnel (rebond géré ailleurs)
			if gate_cell_open(g, cc, rr, tick):
				continue
			var rx0 := -HW + cc * cellW
			var ry0 := -HH + rr * cellH
			var nx := clampf(x, rx0, rx0 + cellW)
			var ny := clampf(y, ry0, ry0 + cellH)
			if (x - nx) * (x - nx) + (y - ny) * (y - ny) <= r * r:
				return true
	return false

## Une balle de rayon r centrée (px,py) PASSE-t-elle par cette ouverture, FORME incluse (rect par
## défaut, round=ellipse inscrite, triangle=isocèle pointe en haut, losange) ? SOURCE DE VÉRITÉ
## UNIQUE : la collision (game), le lint (éditeur) et l'aperçu (editor3d) en dérivent tous.
static func opening_admits(op: Dictionary, px: float, py: float, r: float) -> bool:
	var x: float = op["x"]
	var y: float = op["y"]
	var hw: float = op["hw"]
	var hh: float = op["hh"]
	var dx: float = px - x
	var dy: float = py - y
	var rot: float = float(op.get("rot", 0.0))
	if rot != 0.0:
		# ROTATION de l'ouverture : on tourne le POINT dans le repère de la forme (inverse)
		var ra := deg_to_rad(-rot)
		var ca := cos(ra)
		var sa := sin(ra)
		var tdx := dx * ca - dy * sa
		dy = dx * sa + dy * ca
		dx = tdx
	match String(op.get("shape", "rect")):
		"round":
			var ax: float = hw - r
			var ay: float = hh - r
			if ax <= 0.0 or ay <= 0.0:
				return false
			return (dx * dx) / (ax * ax) + (dy * dy) / (ay * ay) <= 1.0
		"triangle":
			# isocèle inscrit, POINTE EN HAUT écran : A(x, y-hh) B(x+hw, y+hh) C(x-hw, y+hh)
			if dy > hh - r:
				return false
			var el: float = sqrt(hw * hw + 4.0 * hh * hh)
			if (-2.0 * hh * dx + hw * (dy + hh)) / el < r:
				return false
			if (2.0 * hh * dx + hw * (dy + hh)) / el < r:
				return false
			return true
		"losange":
			return absf(dx) * hh + absf(dy) * hw <= hw * hh - r * sqrt(hw * hw + hh * hh)
		_:
			return absf(dx) <= hw - r and absf(dy) <= hh - r

## Contour (n points, sens horaire) d'une ouverture FORMÉE — pour le rendu (comblement rect−forme,
## manchon d'épaisseur, cadre néon) et l'aperçu éditeur. rect → 4 coins exacts (n ignoré).
static func opening_polygon(op: Dictionary, n := 16) -> Array:
	var x: float = op["x"]
	var y: float = op["y"]
	var hw: float = op["hw"]
	var hh: float = op["hh"]
	var shape := String(op.get("shape", "rect"))
	var rot: float = float(op.get("rot", 0.0))
	var pts: Array = []
	if shape == "round":
		for i in range(n):
			var a := TAU * float(i) / float(n)
			pts.append(Vector2(x + cos(a) * hw, y + sin(a) * hh))
		return _rot_pts(pts, x, y, rot)
	var corners: Array
	if shape == "triangle":
		corners = [Vector2(x, y - hh), Vector2(x + hw, y + hh), Vector2(x - hw, y + hh)]
	elif shape == "losange":
		corners = [Vector2(x, y - hh), Vector2(x + hw, y), Vector2(x, y + hh), Vector2(x - hw, y)]
	else:
		corners = [Vector2(x - hw, y - hh), Vector2(x + hw, y - hh), Vector2(x + hw, y + hh), Vector2(x - hw, y + hh)]
		if rot == 0.0:
			return corners   # rect droit : 4 coins exacts, rien à échantillonner
	# SUBDIVISION PAR ARÊTE (coins TOUJOURS inclus → contour EXACT, les cordes sont SUR les arêtes).
	# L'ancienne marche au périmètre pouvait sauter les coins → quads qui coupaient les angles
	# (le bug « ça bug pas mal la rotation dans les ouvertures »).
	var per_edge: int = maxi(1, int(ceil(float(n) / corners.size())))
	for i in range(corners.size()):
		var a: Vector2 = corners[i]
		var b: Vector2 = corners[(i + 1) % corners.size()]
		for k in range(per_edge):
			pts.append(a.lerp(b, float(k) / float(per_edge)))
	return _rot_pts(pts, x, y, rot)

static func _rot_pts(pts: Array, cx: float, cy: float, rot_deg: float) -> Array:
	if rot_deg == 0.0:
		return pts
	var out: Array = []
	var c := Vector2(cx, cy)
	for p in pts:
		out.append(c + ((p as Vector2) - c).rotated(deg_to_rad(rot_deg)))
	return out

## Centre de PASSAGE d'une ouverture (centroïde du triangle, tourné avec la forme) — lint/guidage/aperçu.
static func opening_pass_center(op: Dictionary) -> Vector2:
	var off := Vector2.ZERO
	if String(op.get("shape", "rect")) == "triangle":
		off = Vector2(0.0, float(op["hh"]) / 3.0)
	var rot: float = float(op.get("rot", 0.0))
	if rot != 0.0:
		off = off.rotated(deg_to_rad(rot))
	return Vector2(float(op["x"]), float(op["y"])) + off

## Demi-étendues ALIGNÉES (AABB) d'une ouverture, rotation incluse — pour la découpe rect du rendu.
static func opening_aabb(op: Dictionary) -> Vector2:
	if float(op.get("rot", 0.0)) == 0.0:
		return Vector2(float(op["hw"]), float(op["hh"]))
	var c := Vector2(float(op["x"]), float(op["y"]))
	var m := Vector2(1.0, 1.0)
	for p in opening_polygon(op, 12):
		m.x = maxf(m.x, absf((p as Vector2).x - c.x))
		m.y = maxf(m.y, absf((p as Vector2).y - c.y))
	return m

## Convertit un temps (s) en TICK FIXED_DT (entier déterministe) pour les fonctions multi-cartes.
static func tick_of(t: float) -> int:
	return int(round(t / C.FIXED_DT))

## Base de ROTATION 3 AXES (degrés, coords JEU x droite / y bas / z fond) — SOURCE UNIQUE pour le
## rendu ET la collision des objets pivotés de l'éditeur : le visuel colle exactement au volume OBB.
## Ordre Z·Y·X (le roulis écran « angle » legacy = Z, appliqué en dernier). Éditeur-only (golden intact).
static func rot_basis(rx_deg: float, ry_deg: float, rz_deg: float) -> Basis:
	return Basis(Vector3(0, 0, 1), deg_to_rad(rz_deg)) * Basis(Vector3(0, 1, 0), deg_to_rad(ry_deg)) * Basis(Vector3(1, 0, 0), deg_to_rad(rx_deg))

# ===========================================================================
#  PADDLE ENNEMI (backlog David) — 2e raquette ADVERSE qui apparaît à une profondeur quelques
#  secondes, intercepte la bille sortante et la RENVOIE vers le joueur (pic de difficulté).
#  Distinct du `twin` (raquette ALLIÉE). Marqueurs déterministes via RNG DÉRIVÉ → golden intact.
# ===========================================================================

## Marqueurs de paddle ennemi d'un stage. Déterministe (RNG dérivé). [] si non éligible.
static func gen_enemy_paddles(s: int, seed: int, _dims: Dictionary = {}) -> Array:
	var stage := s + 1
	if stage < 8 or is_boss_stage(s):
		return []
	var erng := RNG.new((seed ^ RNG.imul(s + 1, 0x85EBCA77) ^ 0x27D4EB2F) & RNG.M)
	if erng.next() >= 0.30:   # ~30% des stages éligibles
		return []
	var base := s * C.STAGE_SPAN
	var z := base + C.STAGE_SPAN * (0.45 + 0.25 * erng.next())
	return [{
		"z": z,
		"halfW": 95.0, "halfH": 70.0,
		"maxSpeed": 380.0 + 120.0 * erng.next(),   # vitesse de poursuite BORNÉE (pas parfaite)
		"errorAmp": 40.0 + 40.0 * erng.next(),     # erreur de visée (jouable)
		"id": (RNG.imul(s + 1, 2654435761) ^ seed) & RNG.M,
		"duration": 4.0 + 2.0 * erng.next(),
		"used": false,
	}]
