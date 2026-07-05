## Mur MULTI-OUVERTURES (cœur) : la balle passe PILE aux ouvertures, est bloquée entre, et une
## ouverture dynamique (iris) se referme dans le temps. Même prédicat que game._gate_hit_candidate.
extends SceneTree

const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")
const Game := preload("res://core/game.gd")
const EditorLevel := preload("res://core/editor_level.gd")

var ok := true
var DIMS := {"HALF_W": C.HALF_W_PORTRAIT, "HALF_H": C.HALF_H_PORTRAIT}

func _fail(m: String) -> void:
	ok = false
	printerr("  ❌ " + m)

## passe si la balle (rayon BALL_R) est dans UNE ouverture — copie exacte du test de game.gd
func _passes(ops: Array, x: float, y: float) -> bool:
	for op in ops:
		if absf(x - float(op["x"])) <= float(op["hw"]) - C.BALL_R and absf(y - float(op["y"])) <= float(op["hh"]) - C.BALL_R:
			return true
	return false

func _core_gate(holes: Array) -> Dictionary:
	var lvl := EditorLevel.normalize_level({"gates": [{"id": "g", "z": 1000.0, "opaque": true, "holes": holes}]}, 0)
	return EditorLevel.level_to_chunk(lvl, 0, DIMS)["gates"][0]

func _initialize() -> void:
	# --- 2 ouvertures fixes : gauche (-200,0) et droite (+200,0), 160 large × 300 haut ---
	var cg := _core_gate([
		{"x": -200.0, "y": 0.0, "w": 160.0, "h": 300.0, "mode": "fixed"},
		{"x": 200.0, "y": 0.0, "w": 160.0, "h": 300.0, "mode": "fixed"},
	])
	var ops := Level.gate_openings(cg, 0.0, DIMS)
	if ops.size() != 2:
		_fail("gate_openings devrait renvoyer 2 ouvertures, a %d" % ops.size())
	if not _passes(ops, -200.0, 0.0):
		_fail("balle au trou GAUCHE devrait passer")
	if not _passes(ops, 200.0, 0.0):
		_fail("balle au trou DROIT devrait passer")
	if _passes(ops, 0.0, 0.0):
		_fail("balle au MILIEU (plein) devrait être BLOQUÉE")
	if _passes(ops, 0.0, 260.0):
		_fail("balle en HAUT (plein) devrait être BLOQUÉE")

	# --- ouverture IRIS (elevator) : se referme dynamiquement (hw passe sous BALL_R) ---
	var cg2 := _core_gate([{"x": 0.0, "y": 0.0, "w": 200.0, "h": 200.0, "mode": "elevator", "axis": "x", "period": 3.0}])
	var min_hw := 1e9
	var max_hw := 0.0
	for i in range(120):
		var t := float(i) * 0.05
		var o: Dictionary = Level.gate_openings(cg2, t, DIMS)[0]
		min_hw = minf(min_hw, float(o["hw"]))
		max_hw = maxf(max_hw, float(o["hw"]))
	if max_hw < 95.0:
		_fail("iris: ouverture max trop petite (%f) — devrait s'ouvrir ~100" % max_hw)
	if min_hw > float(C.BALL_R):
		_fail("iris: ne se referme pas assez (min hw=%f > BALL_R=%f) — la balle passerait toujours" % [min_hw, C.BALL_R])

	# --- rétro-compat : un gate SANS holes (legacy) donne 1 ouverture via gate_gap ---
	var legacy := Level._gate({"z": 500.0, "holeX": 0.0, "holeY": 0.0, "holeW": 300.0, "holeH": 300.0})
	if Level.gate_openings(legacy, 0.0, DIMS).size() != 1:
		_fail("legacy (sans holes) devrait donner 1 ouverture")

	# --- OBSTACLE TOURNÉ : la contenance de collision suit la rotation (rect 200×60 tourné à 45°) ---
	var gm := Game.new()
	var ca := cos(deg_to_rad(45.0))
	var sa := sin(deg_to_rad(45.0))
	var hw := 100.0  # demi-largeur (grand côté)
	var hh := 30.0   # demi-hauteur (petit côté)
	# point à 80 le long du GRAND axe tourné (45°) → DEDANS
	if not gm._pt_in_rot(80.0 * ca, 80.0 * sa, hw, hh, ca, sa):
		_fail("obstacle 45°: point sur le grand axe (80) devrait être DEDANS")
	# même distance à l'HORIZONTALE → DEHORS (retombe sur le petit côté de 30 en diagonale)
	if gm._pt_in_rot(80.0, 0.0, hw, hh, ca, sa):
		_fail("obstacle 45°: point horizontal (80,0) devrait être DEHORS")
	# angle 0 = axis-aligné identique (golden-safe)
	if not gm._pt_in_rot(90.0, 0.0, hw, hh, 1.0, 0.0) or gm._pt_in_rot(90.0, 40.0, hw, hh, 1.0, 0.0):
		_fail("angle 0: contenance axis-aligned incohérente")
	# le champ angle se propage bien au cœur
	var och: Dictionary = EditorLevel.level_to_chunk(EditorLevel.normalize_level({"obstacles": [{"id": "o", "z": 1000.0, "x": 0.0, "y": 0.0, "w": 200.0, "h": 60.0, "angle": 45.0}]}, 0), 0, DIMS)["obstacles"][0]
	if absf(float(och.get("angle", 0.0)) - 45.0) > 0.5:
		_fail("angle non propagé au cœur (%s)" % str(och.get("angle")))

	# --- RÉGRESSION (revue Codex) : un mur CASSABLE détruit (broken) ne doit PLUS collisionner ---
	# (sinon la balle rebondit sur un mur INVISIBLE et re-score en boucle avec des PV négatifs).
	var gm2 := Game.new()
	gm2.start_game(1, 0.0)
	if gm2.balls.is_empty():
		_fail("start_game aurait dû servir une balle")
	else:
		var bb = gm2.balls[0]
		bb.stuck = false
		bb.prevZ = 990.0; bb.z = 1010.0
		bb._prevX = 0.0; bb._prevY = 0.0; bb.x = 0.0; bb.y = 0.0
		var wall := {"z": 1000.0, "opaque": true, "holes": [], "cassable": true, "hp": 0, "kind": "hole"}
		if gm2._gate_hit_candidate(bb, wall) == null:
			_fail("mur cassable PLEIN (intact) devrait être un candidat de collision")
		wall["broken"] = true
		if gm2._gate_hit_candidate(bb, wall) != null:
			_fail("mur cassable DÉTRUIT (broken) ne doit PLUS collisionner")

	print("✅ MULTIHOLE OK" if ok else "❌ MULTIHOLE FAIL")
	quit(0 if ok else 1)
