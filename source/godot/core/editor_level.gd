## EditorLevel.gd -- format de niveaux faits main + conversion vers les chunks Game.
## Le format est volontairement proche des dictionnaires du core pour rester testable en headless.
class_name EditorLevel
extends RefCounted

const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")

const VERSION := 1
const GATE_MODES := ["fixed", "porte", "elevator", "slider", "grow"]   # porte = cycle ouvert/fermé réglable
const GATE_AXES := ["x", "y"]
## FORME du mur : quelle PORTION du couloir est pleine (le reste = ouvert, la balle passe autour).
const COVER_KINDS := ["plein", "gauche", "droite", "haut", "bas", "quart_hg", "quart_hd", "quart_bg", "quart_bd"]
const WALL_THICK_DEF := 220.0
const OBSTACLE_KINDS := ["block", "brick", "bumper", "electric", "guillotine"]
const OBSTACLE_MODES := ["fixed", "move_x", "move_y", "move_ab"]
const SHAPES := ["box", "sphere", "cylinder", "cone", "pyramid"]   # formes 3D d'obstacle (éditeur)
const HOLE_SHAPES := ["rect", "round", "triangle", "losange"]      # formes d'OUVERTURE de mur
const POWER_KINDS := ["life", "bigger", "glue", "slow", "multi", "twin", "pierce", "shield", "x2", "smaller", "fast", "fog"]
const FLOORS := ["grid", "checker_soft", "disco", "ice", "casino", "lava", "stars"]
const LIGHTS := ["normal", "dark", "pulse", "strobe", "disco"]

static func default_pack(count := 1) -> Dictionary:
	var levels: Array = []
	for i in range(maxi(1, int(count))):
		levels.append(default_level(i))
	return {
		"version": VERSION,
		"title": "Ricochey editor pack",
		"levels": levels,
		"library": [],   # BIBLIOTHÈQUE DE MOTIFS (groupes réutilisables) — jamais lue par level_to_chunk
	}

## Niveau VIDE (toile vierge) — David construit tout lui-même. Juste un thème par défaut.
static func default_level(index := 0) -> Dictionary:
	return normalize_level({
		"name": "LEVEL %02d" % (index + 1),
		"theme": {
			"hue": 0.58,
			"sat": 0.72,
			"valK": 0.48,
			"rainbow": false,
			"floor": "grid",
			"light": "normal",
		},
		"gates": [],
		"obstacles": [],
		"powerups": [],
		"magnets": [],
		"finishes": [],
	}, index)

static func normalize_pack(raw) -> Dictionary:
	if typeof(raw) != TYPE_DICTIONARY:
		return default_pack()
	var src: Dictionary = raw
	var levels_raw = src.get("levels", [])
	var levels: Array = []
	if typeof(levels_raw) == TYPE_ARRAY:
		for i in range(levels_raw.size()):
			levels.append(normalize_level(levels_raw[i], i))
	if levels.is_empty():
		levels.append(default_level(0))
	# BIBLIOTHÈQUE DE MOTIFS : [{name, items:[{kind, dz, e}]}] — e re-normalisé par type à l'ESTAMPAGE
	# (pas ici : z relatif dz serait clampé par _local_z). Sanitize structurel seulement.
	var library: Array = []
	var lib_raw = src.get("library", [])
	if typeof(lib_raw) == TYPE_ARRAY:
		for m in lib_raw:
			if typeof(m) != TYPE_DICTIONARY or typeof(m.get("items")) != TYPE_ARRAY:
				continue
			var items: Array = []
			for it in m["items"]:
				if typeof(it) == TYPE_DICTIONARY and typeof(it.get("e")) == TYPE_DICTIONARY and String(it.get("kind", "")) != "":
					items.append({"kind": String(it["kind"]), "dz": float(it.get("dz", 0.0)), "e": (it["e"] as Dictionary).duplicate(true)})
			if not items.is_empty():
				library.append({"name": String(m.get("name", "Motif")), "items": items})
	# COULEURS RÉCENTES (rangée « récents » du nuancier, partagée entre tous les niveaux du pack)
	var recents: Array = []
	var rec_raw = src.get("recent_colors", [])
	if typeof(rec_raw) == TYPE_ARRAY:
		for rc in rec_raw:
			var s := _color_str(rc)
			if s != "" and not recents.has(s) and recents.size() < 6:
				recents.append(s)
	return {
		"version": VERSION,
		"title": String(src.get("title", "Ricochey editor pack")),
		"levels": levels,
		"library": library,
		"recent_colors": recents,
	}

static func normalize_level(raw, index := 0) -> Dictionary:
	var src: Dictionary = raw if typeof(raw) == TYPE_DICTIONARY else {}
	var out := {
		"name": String(src.get("name", "LEVEL %02d" % (index + 1))),
		"theme": _normalize_theme(src.get("theme", {})),
		# STATUT de production (pilotage de la campagne) : brouillon → testé → validé.
		# IGNORÉ par level_to_chunk (invisible du cœur/golden) — pur métadonnée d'atelier.
		"status": _one_of(String(src.get("status", "brouillon")), ["brouillon", "teste", "valide"], "brouillon"),
		# TEMPS AUTEUR : durée du dernier test complet réussi (calibre les médailles) — métadonnée d'atelier.
		"author_time": maxf(0.0, float(src.get("author_time", 0.0))),
		# LONGUEUR du niveau (z) : réglable PAR NIVEAU dans l'éditeur (défaut = STAGE_SPAN standard).
		# Le cœur (game.editor_level_base/span) cumule ces longueurs ; le procédural n'est PAS concerné.
		"span": clampf(float(src.get("span", C.STAGE_SPAN)), 4800.0, 43200.0),
		# Métadonnée HUD uniquement : conseille portrait/wide quand le layout aide vraiment.
		"orientation": _normalize_orientation(src.get("orientation", {})),
		"gates": [],
		"obstacles": [],
		"powerups": [],
		"magnets": [],
		"finishes": [],
	}
	for i in range(_array(src, "gates").size()):
		out["gates"].append(_normalize_gate(_array(src, "gates")[i], i))
	for i in range(_array(src, "obstacles").size()):
		out["obstacles"].append(_normalize_obstacle(_array(src, "obstacles")[i], i))
	for i in range(_array(src, "powerups").size()):
		out["powerups"].append(_normalize_powerup(_array(src, "powerups")[i], i))
	for i in range(_array(src, "magnets").size()):
		out["magnets"].append(_normalize_magnet(_array(src, "magnets")[i], i))
	for i in range(_array(src, "finishes").size()):
		out["finishes"].append(_normalize_finish(_array(src, "finishes")[i], i))
	return out

static func _normalize_orientation(raw) -> Dictionary:
	var src: Dictionary = raw if typeof(raw) == TYPE_DICTIONARY else {}
	return {
		"pref": _one_of(String(src.get("pref", "neutral")), ["neutral", "portrait", "wide"], "neutral"),
		"hint": String(src.get("hint", "")).left(64),
	}

## POSITIONS PROPORTIONNELLES (compat iPad/iPhone, idée David) : les x du pack vivent en espace
## NOMINAL 360 ; au build du chunk on les met à l'échelle du couloir RÉEL (k = HALF_W/360), TAILLES
## ABSOLUES conservées (la balle ne rétrécit pas → tout ce qui passe sur iPad passe ailleurs), puis
## clamp pour rester dans le couloir. k=1 quand HALF_W=360 (tests/goldens : inchangés bit à bit).
static func _sx(x: float, k: float, half_size: float, hw_world: float) -> float:
	var m: float = maxf(0.0, hw_world - minf(half_size, hw_world))
	return clampf(x * k, -m, m)

static func level_to_chunk(level: Dictionary, stage_index: int, dims: Dictionary = {}, base_override := -1.0) -> Dictionary:
	var l := normalize_level(level, stage_index)
	# base = position z absolue du niveau. Override (longueurs variables) sinon formule standard.
	var base := base_override if base_override >= 0.0 else float(stage_index) * C.STAGE_SPAN
	var lspan := float(l.get("span", C.STAGE_SPAN))
	var k: float = _hw(dims) / float(C.HALF_W_PORTRAIT)   # PROPORTIONS : positions ×k, tailles absolues
	var gates: Array = []
	var obstacles: Array = []
	var powerups: Array = []
	var magnets: Array = []
	for g in l["gates"]:
		gates.append(_gate_to_core(g, base, lspan, k))
	for o in l["obstacles"]:
		obstacles.append(_obstacle_to_core(o, base, lspan, k))
	for p in l["powerups"]:
		powerups.append(Level._pow({
			"z": base + _local_z(float(p["z"]), lspan),
			"x": clampf(float(p["x"]) * k, -_hw(dims), _hw(dims)),
			"y": clampf(float(p["y"]), -_hh(dims), _hh(dims)),
			"kind": p["kind"],
			"taken": false,
		}))
	for m in l["magnets"]:
		magnets.append({
			"z": base + _local_z(float(m["z"]), lspan),
			"zr": clampf(float(m["zr"]), 80.0, 900.0),
			"side": int(clampi(int(m["side"]), 0, 3)),
			"strength": clampf(float(m["strength"]), 80.0, 1800.0),
			# aimant LIBRE : point d'attraction (x,y) + pose/taille pour le rendu volumique
			"x": clampf(float(m.get("x", 0.0)) * k, -_hw(dims), _hw(dims)),
			"y": float(m.get("y", 0.0)),
			"rx": float(m.get("rx", 0.0)),
			"ry": float(m.get("ry", 0.0)),
			"rz": float(m.get("rz", 0.0)),
			"size": float(m.get("size", 1.0)),
			"thick": float(m.get("thick", 44.0)),
		})
	var finishes: Array = []
	for f in l.get("finishes", []):
		finishes.append({"z": base + _local_z(float(f["z"]), lspan)})
	return {"gates": gates, "obstacles": obstacles, "powerups": powerups, "magnets": magnets, "finishes": finishes}

static func duplicate_level(level: Dictionary, index := 0) -> Dictionary:
	var copy: Dictionary = normalize_level(level, index).duplicate(true)
	copy["name"] = "%s COPY" % String(copy["name"])
	for group in ["gates", "obstacles", "powerups", "magnets", "finishes"]:
		for e in copy[group]:
			e["id"] = "%s_%d" % [String(e["id"]), Time.get_ticks_msec() % 100000]
	return copy

static func _normalize_theme(raw) -> Dictionary:
	var src: Dictionary = raw if typeof(raw) == TYPE_DICTIONARY else {}
	return {
		"hue": clampf(float(src.get("hue", 0.58)), 0.0, 1.0),
		"sat": clampf(float(src.get("sat", 0.72)), 0.0, 1.0),
		"valK": clampf(float(src.get("valK", 0.48)), 0.08, 1.0),
		"rainbow": bool(src.get("rainbow", false)),
		"floor": _one_of(String(src.get("floor", "grid")), FLOORS, "grid"),
		"light": _one_of(String(src.get("light", "normal")), LIGHTS, "normal"),
	}

## Un MUR = une ou plusieurs OUVERTURES (holes). Rétro-compatible : un ancien gate à champs
## holeX/holeY/holeW/holeH est converti en une seule ouverture. Chaque ouverture a son mode dynamique.
static func _normalize_gate(raw, i: int) -> Dictionary:
	var src: Dictionary = raw if typeof(raw) == TYPE_DICTIONARY else {}
	var holes: Array = []
	var raw_holes = src.get("holes")
	if typeof(raw_holes) == TYPE_ARRAY:
		# champ `holes` présent (même VIDE = mur PLEIN) → on l'utilise tel quel
		for j in range(raw_holes.size()):
			holes.append(_normalize_hole(raw_holes[j]))
	else:
		# legacy (pas de champ holes) → synthétise UNE ouverture depuis holeX/holeY/holeW/holeH
		holes.append(_normalize_hole({
			"x": src.get("holeX", 0.0), "y": src.get("holeY", 0.0),
			"w": src.get("holeW", 360.0), "h": src.get("holeH", 260.0),
			"mode": src.get("mode", "fixed"), "axis": src.get("axis", "x"),
			"period": src.get("period", 3.0), "amp": src.get("amp", 160.0), "phase": src.get("phase", 0.0),
		}))
	return {
		"id": String(src.get("id", "gate_%d" % i)),
		"z": _local_z(float(src.get("z", 1000.0 + i * 900.0))),
		"opaque": bool(src.get("opaque", false)),
		"holeShape": int(src.get("holeShape", 0)),
		"holes": holes,
		"cassable": bool(src.get("cassable", false)),               # attribut : le mur peut être cassé
		"hp": int(clampi(int(src.get("hp", 3)), 1, 60)),            # 3 coups par défaut (David « taper/rebondir 3 fois avant de casser »)
		"thick": clampf(float(src.get("thick", WALL_THICK_DEF)), 40.0, 700.0),   # PROFONDEUR Z du mur (slab), au choix
		"cover": _one_of(String(src.get("cover", "plein")), COVER_KINDS, "plein"),  # FORME rapide : plein/demi/quart
		"color": _color_str(src.get("color", "")),                  # couleur PERSO du mur (hex), "" = teinte du décor
		# PAVÉ de taille LIBRE (partie pleine du couloir) : largeur X = w, hauteur Y = h, position x/y. Défaut = tout le couloir.
		"x": clampf(float(src.get("x", 0.0)), -float(C.HALF_W_PORTRAIT), float(C.HALF_W_PORTRAIT)),
		"y": clampf(float(src.get("y", 0.0)), -float(C.HALF_H_PORTRAIT), float(C.HALF_H_PORTRAIT)),
		"w": clampf(float(src.get("w", 2.0 * float(C.HALF_W_PORTRAIT))), 40.0, 2.0 * float(C.HALF_W_PORTRAIT)),
		"h": clampf(float(src.get("h", 2.0 * float(C.HALF_H_PORTRAIT))), 40.0, 2.0 * float(C.HALF_H_PORTRAIT)),
	}

static func _normalize_hole(raw) -> Dictionary:
	var src: Dictionary = raw if typeof(raw) == TYPE_DICTIONARY else {}
	return {
		"shape": _one_of(String(src.get("shape", "rect")), HOLE_SHAPES, "rect"),
		"rot": clampf(float(src.get("rot", 0.0)), -180.0, 180.0),   # rotation de la FORME dans le plan du mur
		"x": clampf(float(src.get("x", 0.0)), -float(C.HALF_W_PORTRAIT), float(C.HALF_W_PORTRAIT)),
		"y": clampf(float(src.get("y", 0.0)), -float(C.HALF_H_PORTRAIT), float(C.HALF_H_PORTRAIT)),
		"w": clampf(float(src.get("w", 220.0)), 60.0, float(C.HALF_W_PORTRAIT) * 2.0),
		"h": clampf(float(src.get("h", 200.0)), 60.0, float(C.HALF_H_PORTRAIT) * 2.0),
		"mode": _one_of(String(src.get("mode", "fixed")), GATE_MODES, "fixed"),
		"axis": _one_of(String(src.get("axis", "x")), GATE_AXES, "x"),
		"period": clampf(float(src.get("period", 3.0)), 0.4, 12.0),
		"amp": clampf(float(src.get("amp", 160.0)), 0.0, 800.0),
		"phase": float(src.get("phase", 0.0)),
		# PORTE cyclique : temps OUVERT / temps FERMÉ / durée de transition (réglés dans l'éditeur)
		"open_t": clampf(float(src.get("open_t", 2.0)), 0.2, 20.0),
		"close_t": clampf(float(src.get("close_t", 1.5)), 0.2, 20.0),
		"trans_t": clampf(float(src.get("trans_t", 0.5)), 0.1, 4.0),
	}

## mode d'édition (fixed/elevator/slider/grow) → kind cœur d'une ouverture (hole/iris/slide/grow).
static func _hole_kind(mode: String) -> String:
	match mode:
		"porte": return "door"
		"elevator": return "iris"
		"slider": return "slide"
		"grow": return "grow"
	return "hole"

static func _normalize_obstacle(raw, i: int) -> Dictionary:
	var src: Dictionary = raw if typeof(raw) == TYPE_DICTIONARY else {}
	return {
		"id": String(src.get("id", "obs_%d" % i)),
		"z": _local_z(float(src.get("z", 1400.0 + i * 900.0))),
		"x": clampf(float(src.get("x", 0.0)), -float(C.HALF_W_PORTRAIT), float(C.HALF_W_PORTRAIT)),
		"y": clampf(float(src.get("y", 0.0)), -float(C.HALF_H_PORTRAIT), float(C.HALF_H_PORTRAIT)),
		"w": clampf(float(src.get("w", 180.0)), 40.0, float(C.HALF_W_PORTRAIT) * 2.0),
		"h": clampf(float(src.get("h", 160.0)), 40.0, float(C.HALF_H_PORTRAIT) * 2.0),
		"d": clampf(float(src.get("d", 200.0)), 20.0, 900.0),          # PROFONDEUR Z (épaisseur du bloc dans le couloir)
		"kind": _one_of(String(src.get("kind", "block")), OBSTACLE_KINDS, "block"),
		"mode": _one_of(String(src.get("mode", "fixed")), OBSTACLE_MODES, "fixed"),
		"amp": clampf(float(src.get("amp", 0.0)), 0.0, 900.0),
		"speed": clampf(float(src.get("speed", 1.0)), 0.1, 9.0),
		"phase": float(src.get("phase", 0.0)),
		"hp": int(clampi(int(src.get("hp", 3)), 1, 60)),
		"drop": _one_of(String(src.get("drop", "")), [""] + POWER_KINDS, ""),
		"angle": fmod(float(src.get("angle", 0.0)) + 360.0, 360.0),   # rotation Z (roulis écran) — gestes 2 doigts
		"rx": clampf(float(src.get("rx", 0.0)), -180.0, 180.0),        # rotation X (bascule) → volume OBB 3D
		"ry": clampf(float(src.get("ry", 0.0)), -180.0, 180.0),        # rotation Y (pivot)   → volume OBB 3D
		"cube": bool(src.get("cube", false)),                          # rendu bloc 3D (case pleine Minecraft)
		"shape": _one_of(String(src.get("shape", "box")), SHAPES, "box"),   # forme 3D (sphère/cône/…)
		"locked": bool(src.get("locked", false)),                      # VERROUILLÉ : gestes 3D ignorés
		"x2": clampf(float(src.get("x2", float(src.get("x", 0.0)))), -float(C.HALF_W_PORTRAIT), float(C.HALF_W_PORTRAIT)),
		"y2": clampf(float(src.get("y2", float(src.get("y", 0.0)))), -float(C.HALF_H_PORTRAIT), float(C.HALF_H_PORTRAIT)),
		"travel_t": clampf(float(src.get("travel_t", 2.0)), 0.3, 20.0),   # durée du trajet A→B (s)
		"pause_t": clampf(float(src.get("pause_t", 0.5)), 0.0, 20.0),     # pause aux extrémités (s)
		"cassable": bool(src.get("cassable", false)),                  # attribut : cet obstacle peut être cassé
		"color": _color_str(src.get("color", "")),                     # override couleur (hex "rrggbb"), "" = couleur du décor
	}

## Couleur d'override (obstacle) stockée en HEX ("rrggbb") pour rester JSON-sérialisable. "" = pas d'override.
static func _color_str(v) -> String:
	if typeof(v) == TYPE_COLOR:
		return (v as Color).to_html(false)
	var s := String(v).strip_edges().trim_prefix("#")
	if s.length() != 6 and s.length() != 8:
		return ""
	for i in s.length():   # valide les CHIFFRES HEX (sinon Color.html rend un obstacle NOIR au lieu de crasher)
		if not "0123456789abcdef".contains(s[i].to_lower()):
			return ""
	return s

static func _normalize_powerup(raw, i: int) -> Dictionary:
	var src: Dictionary = raw if typeof(raw) == TYPE_DICTIONARY else {}
	return {
		"id": String(src.get("id", "loot_%d" % i)),
		"z": _local_z(float(src.get("z", 1200.0 + i * 900.0))),
		"x": clampf(float(src.get("x", 0.0)), -float(C.HALF_W_PORTRAIT), float(C.HALF_W_PORTRAIT)),
		"y": clampf(float(src.get("y", 0.0)), -float(C.HALF_H_PORTRAIT), float(C.HALF_H_PORTRAIT)),
		"kind": _one_of(String(src.get("kind", "life")), POWER_KINDS, "life"),
	}

## LIGNE D'ARRIVÉE : franchir son plan = campagne GAGNÉE (l'« ARRIVÉE » du Light Corridor original).
static func _normalize_finish(raw, i: int) -> Dictionary:
	var src: Dictionary = raw if typeof(raw) == TYPE_DICTIONARY else {}
	return {
		"id": String(src.get("id", "finish_%d" % i)),
		"z": _local_z(float(src.get("z", 3000.0))),
		"locked": bool(src.get("locked", false)),
	}

static func _normalize_magnet(raw, i: int) -> Dictionary:
	var src: Dictionary = raw if typeof(raw) == TYPE_DICTIONARY else {}
	var side := int(clampi(int(src.get("side", 0)), 0, 3))
	# POSITION LIBRE 3 AXES + ROTATION 3 AXES + taille/épaisseur (demande David : « pas une feuille »).
	# Défauts dérivés de `side` → les packs existants (aimants muraux) gardent leur place et leur pose.
	var defx := 0.0; var defy := 0.0; var defrz := 0.0
	match side:
		0: defx = -float(C.HALF_W_PORTRAIT); defrz = 90.0
		1: defx = float(C.HALF_W_PORTRAIT); defrz = -90.0
		2: defy = -float(C.HALF_H_PORTRAIT); defrz = 180.0
		3: defy = float(C.HALF_H_PORTRAIT)
	return {
		"id": String(src.get("id", "magnet_%d" % i)),
		"z": _local_z(float(src.get("z", 1600.0 + i * 1000.0))),
		"side": side,
		"x": clampf(float(src.get("x", defx)), -float(C.HALF_W_PORTRAIT), float(C.HALF_W_PORTRAIT)),
		"y": clampf(float(src.get("y", defy)), -float(C.HALF_H_PORTRAIT), float(C.HALF_H_PORTRAIT)),
		"rx": clampf(float(src.get("rx", 0.0)), -180.0, 180.0),
		"ry": clampf(float(src.get("ry", 0.0)), -180.0, 180.0),
		"rz": clampf(float(src.get("rz", defrz)), -180.0, 180.0),
		"size": clampf(float(src.get("size", 1.0)), 0.4, 3.0),
		"thick": clampf(float(src.get("thick", 44.0)), 10.0, 160.0),
		"zr": clampf(float(src.get("zr", 260.0)), 80.0, 900.0),
		"strength": clampf(float(src.get("strength", 720.0)), 80.0, 1800.0),
		"locked": bool(src.get("locked", false)),
	}

## Ouvertures PRÉ-DÉFINIES par la FORME du mur (plein/demi/quart) : on OUVRE la portion NON pleine (la balle
## passe autour). Coords dans le repère portrait (±HALF_W/H_PORTRAIT) ; le rendu/collision les mappent aux dims.
## Rappel : y<0 = HAUT. Un trou plus grand que le couloir est clampé → couvre pile la moitié voulue.
static func _cover_holes(cover: String) -> Array:
	var FW := float(C.HALF_W_PORTRAIT)
	var FH := float(C.HALF_H_PORTRAIT)
	var right := {"x": FW, "y": 0.0, "w": 2.0 * FW, "h": 2.0 * FH}    # ouvre x>0 (plein à GAUCHE)
	var left := {"x": -FW, "y": 0.0, "w": 2.0 * FW, "h": 2.0 * FH}    # ouvre x<0 (plein à DROITE)
	var bottom := {"x": 0.0, "y": FH, "w": 2.0 * FW, "h": 2.0 * FH}   # ouvre y>0 = bas (plein en HAUT)
	var top := {"x": 0.0, "y": -FH, "w": 2.0 * FW, "h": 2.0 * FH}     # ouvre y<0 = haut (plein en BAS)
	match cover:
		"gauche": return [right]
		"droite": return [left]
		"haut": return [bottom]
		"bas": return [top]
		"quart_hg": return [right, bottom]   # plein = haut-gauche (x<0 ET y<0)
		"quart_hd": return [left, bottom]    # plein = haut-droite
		"quart_bg": return [right, top]      # plein = bas-gauche
		"quart_bd": return [left, top]       # plein = bas-droite
	return []   # "plein"

static func _cover_hole_core(h: Dictionary) -> Dictionary:
	return {"x": h["x"], "y": h["y"], "w": h["w"], "h": h["h"], "kind": "hole", "axis": "x", "period": 3.0, "phase": 0.0, "amp": 0.0}

static func _strip_hole(ax: float, bx: float, ay: float, by: float) -> Dictionary:
	return {"x": (ax + bx) * 0.5, "y": (ay + by) * 0.5, "w": bx - ax, "h": by - ay, "kind": "hole", "axis": "x", "period": 3.0, "phase": 0.0, "amp": 0.0}

## Ouvertures = COMPLÉMENT du pavé plein {cx,cy,cw,ch} dans le couloir → la balle passe TOUT AUTOUR du pavé.
## 4 bandes (gauche/droite pleine hauteur, haut/bas sur la largeur du pavé) ; celles à taille nulle sont omises.
static func _rect_complement_holes(cx: float, cy: float, cw: float, ch: float) -> Array:
	var FW := float(C.HALF_W_PORTRAIT)
	var FH := float(C.HALF_H_PORTRAIT)
	var x0 := maxf(-FW, cx - cw * 0.5)
	var x1 := minf(FW, cx + cw * 0.5)
	var y0 := maxf(-FH, cy - ch * 0.5)
	var y1 := minf(FH, cy + ch * 0.5)
	var out: Array = []
	if x0 > -FW + 0.5: out.append(_strip_hole(-FW, x0, -FH, FH))   # bande GAUCHE
	if x1 < FW - 0.5: out.append(_strip_hole(x1, FW, -FH, FH))     # bande DROITE
	if y0 > -FH + 0.5: out.append(_strip_hole(x0, x1, -FH, y0))    # bande HAUT (sur la largeur du pavé)
	if y1 < FH - 0.5: out.append(_strip_hole(x0, x1, y1, FH))      # bande BAS
	return out

static func _gate_to_core(g: Dictionary, base: float, span := -1.0, k := 1.0) -> Dictionary:
	var holes: Array = g.get("holes", [])
	var core_holes: Array = []
	for h in _cover_holes(String(g.get("cover", "plein"))):   # FORME rapide (demi/quart)
		core_holes.append(_cover_hole_core(h))
	# PAVÉ de taille libre : on ouvre tout ce qui est HORS du pavé {x,y,w,h} (défaut = tout le couloir → rien à ouvrir)
	for h in _rect_complement_holes(float(g.get("x", 0.0)), float(g.get("y", 0.0)), float(g.get("w", 2.0 * float(C.HALF_W_PORTRAIT))), float(g.get("h", 2.0 * float(C.HALF_H_PORTRAIT)))):
		core_holes.append(h)
	for h in holes:
		var _ha = h["amp"]
		if _ha != null and String(h.get("axis", "x")) == "x":
			_ha = float(_ha) * k   # amplitude LATÉRALE proportionnelle (le trou glisse dans le couloir réel)
		core_holes.append({
			"x": _sx(float(h["x"]), k, float(h["w"]) * 0.5, float(C.HALF_W_PORTRAIT) * k), "y": float(h["y"]), "w": float(h["w"]), "h": float(h["h"]),
			"kind": _hole_kind(String(h["mode"])),
			"axis": h["axis"], "period": h["period"], "phase": h["phase"], "amp": _ha,
			"shape": String(h.get("shape", "rect")), "rot": float(h.get("rot", 0.0)), "open_t": h.get("open_t", 2.0), "close_t": h.get("close_t", 1.5), "trans_t": h.get("trans_t", 0.5),
		})
	var first: Dictionary = holes[0] if holes.size() > 0 else {"x": 0.0, "y": 0.0, "w": 200.0, "h": 200.0}
	return Level._gate({
		"z": base + _local_z(float(g["z"]), span),
		"holeX": float(first["x"]),
		"holeY": float(first["y"]),
		"holeW": float(first["w"]),
		"holeH": float(first["h"]),
		"opaque": g["opaque"],
		"kind": "hole",
		"holes": core_holes,   # >=1 ouverture → collision/rendu via Level.gate_openings
		"holeShape": g["holeShape"],
		"cassable": bool(g.get("cassable", false)),
		"hp": int(g.get("hp", 3)) if bool(g.get("cassable", false)) else null,   # PV du mur si cassable (3 par défaut)
		"thick": float(g.get("thick", WALL_THICK_DEF)),   # ÉPAISSEUR (slab) transmise au rendu
		"color": String(g.get("color", "")),              # couleur perso (hex) → rendu ; "" = décor
		"label": null,
	})

static func _obstacle_to_core(o: Dictionary, base: float, span := -1.0, k := 1.0) -> Dictionary:
	var kind = null
	var electric := false
	# CASSABLE = attribut : n'importe quel obstacle/cube peut être cassable (a des PV). (« brick » = compat legacy.)
	var breakable := bool(o.get("cassable", false)) or String(o["kind"]) == "brick"
	var hp = int(o.get("hp", 3)) if breakable else null
	match String(o["kind"]):
		"brick":
			kind = "brick"
		"bumper":
			kind = "bumper"
		"electric":
			electric = true
		"guillotine":
			kind = "guillotine"
	var axis = null
	if o["mode"] == "move_x":
		axis = "x"
	elif o["mode"] == "move_y":
		axis = "y"
	var is_move_ab := String(o.get("mode", "fixed")) == "move_ab"
	var _oamp = o["amp"] if (o["mode"] == "move_x" or o["mode"] == "move_y") else null
	if _oamp != null and o["mode"] == "move_x":
		_oamp = float(_oamp) * k
	return Level._obs({
		"z": base + _local_z(float(o["z"]), span),
		"x": _sx(float(o["x"]), k, float(o["w"]) * 0.5, float(C.HALF_W_PORTRAIT) * k),
		"y": o["y"],
		"w": o["w"],
		"h": o["h"],
		"d": float(o.get("d", 200.0)),          # profondeur Z (rendu bloc)
		"kind": kind,
		"electric": electric,
		"hp": hp,
			"axis": axis,
			"amp": _oamp if axis != null else null,
			"speed": o["speed"] if axis != null else null,
			"phase": o["phase"] if (axis != null or is_move_ab) else null,
		"drops": o["drop"] if String(o["drop"]) != "" else null,
		"angle": float(o.get("angle", 0.0)),   # rotation écran (collision + rendu tournés)
		"rx": float(o.get("rx", 0.0)),          # rotations 3D → collision OBB + rendu boîte pivotée
		"ry": float(o.get("ry", 0.0)),
		"shape": String(o.get("shape", "box")),  # forme 3D (collision + rendu dédiés)
		# VA-ET-VIENT A→B : les clés ne partent au cœur QUE si le mode est actif (sinon statique)
			"x2": (_sx(float(o.get("x2", 0.0)), k, float(o["w"]) * 0.5, float(C.HALF_W_PORTRAIT) * k) if is_move_ab else null),
			"y2": (float(o.get("y2", 0.0)) if is_move_ab else null),
			"travel_t": (float(o.get("travel_t", 2.0)) if is_move_ab else null),
			"pause_t": (float(o.get("pause_t", 0.5)) if is_move_ab else null),
		"cube": bool(o.get("cube", false)),     # rendu bloc 3D
		"cassable": breakable,                  # rendu FISSURÉ (attribut cassable)
		"color": String(o.get("color", "")),    # override couleur (hex) → rendu; "" = décor
	})

static func _array(src: Dictionary, key: String) -> Array:
	var v = src.get(key, [])
	return v if typeof(v) == TYPE_ARRAY else []

static func _one_of(v: String, options: Array, fallback: String) -> String:
	return v if options.has(v) else fallback

static func _local_z(z: float, span := -1.0) -> float:
	var s := span if span > 0.0 else float(C.STAGE_SPAN)   # défaut = longueur standard (golden intact)
	return clampf(z, 120.0, s - 120.0)

static func _hw(dims: Dictionary) -> float:
	return float(dims.get("HALF_W", C.HALF_W))

static func _hh(dims: Dictionary) -> float:
	return float(dims.get("HALF_H", C.HALF_H))
