## Test HEADLESS : murs MULTI-CARTES (core/level.gd gen_multi_gates / gate_cell_open / collision).
## Vérifie : déterminisme (RNG dérivé), GARANTIE de jouabilité (chemin ouvert connexe à TOUT tick),
## et la collision disque-bille (cellule ouverte = passe, fermée = bloque).
## Lancer : Godot --headless --path . --script res://tests/test_multi.gd
extends SceneTree

const Level := preload("res://core/level.gd")
const C := preload("res://core/constants.gd")

var _ok := true
func _fail(m: String) -> void:
	_ok = false
	printerr("  ❌ " + m)

func _initialize() -> void:
	C.set_world_mode(true, 1.6)
	var dims := {"HALF_W": C.HALF_W, "HALF_H": C.HALF_H}
	var seed := 12345

	# trouve un stage qui PRODUIT un mur multi
	var found_s := -1
	var g: Dictionary = {}
	for s in range(6, 240):
		if Level.is_boss_stage(s):
			continue
		var arr: Array = Level.gen_multi_gates(s, seed, dims)
		if arr.size() > 0:
			found_s = s
			g = arr[0]
			break
	if found_s < 0:
		_fail("aucun mur multi généré sur 234 stages (génération cassée ?)")
		_done()
		return

	var cols: int = g["gridCols"]
	var rows: int = g["gridRows"]
	print("  • mur multi au stage %d : grille %dx%d, %d chemins" % [found_s + 1, cols, rows, (g["pathMasks"] as Array).size()])

	# A) DÉTERMINISME : régénérer le même (stage, seed) -> masks identiques
	var g2: Dictionary = Level.gen_multi_gates(found_s, seed, dims)[0]
	if g2["pathMasks"] != g["pathMasks"] or int(g2["patternSalt"]) != int(g["patternSalt"]):
		_fail("non déterministe : régénération différente")

	# B) GARANTIE : chaque masque de chemin connecte bord gauche↔droit (validé BFS)
	for m in (g["pathMasks"] as Array):
		if not Level._mask_connects_lr(int(m), cols, rows):
			_fail("un masque de chemin n'est PAS connexe gauche-droite (injouable)")

	# C) JOUABILITÉ : à TOUT tick d'un cycle complet, AU MOINS une cellule est ouverte
	var cycle: int = int(g["pathSlotTicks"]) * (g["pathMasks"] as Array).size()
	for tick in range(0, cycle + 1, 5):
		var open_count := 0
		for cc in range(cols):
			for rr in range(rows):
				if Level.gate_cell_open(g, cc, rr, tick):
					open_count += 1
		if open_count == 0:
			_fail("tick %d : AUCUNE cellule ouverte (mur infranchissable)" % tick)
			break

	# D) COLLISION : cellule ouverte = passe ; cellule fermée = bloque (au même tick)
	var cellW := 2.0 * C.HALF_W / cols
	var cellH := 2.0 * C.HALF_H / rows
	var tick0 := 0
	var open_cell := Vector2i(-1, -1)
	var closed_cell := Vector2i(-1, -1)
	for cc in range(cols):
		for rr in range(rows):
			if Level.gate_cell_open(g, cc, rr, tick0):
				if open_cell.x < 0:
					open_cell = Vector2i(cc, rr)
			elif closed_cell.x < 0:
				closed_cell = Vector2i(cc, rr)
	if open_cell.x >= 0:
		var ox := -C.HALF_W + (open_cell.x + 0.5) * cellW
		var oy := -C.HALF_H + (open_cell.y + 0.5) * cellH
		if Level.gate_multi_blocks_ball(g, ox, oy, tick0, C.BALL_R, dims):
			_fail("cellule OUVERTE bloque à tort la bille")
	if closed_cell.x >= 0:
		var cxv := -C.HALF_W + (closed_cell.x + 0.5) * cellW
		var cyv := -C.HALF_H + (closed_cell.y + 0.5) * cellH
		if not Level.gate_multi_blocks_ball(g, cxv, cyv, tick0, C.BALL_R, dims):
			_fail("cellule FERMÉE ne bloque PAS la bille")

	_done()

func _done() -> void:
	if _ok:
		print("✅ MULTI GODOT OK (déterminisme + garantie chemin + collision)")
	else:
		printerr("❌ MULTI GODOT FAIL")
	quit(0 if _ok else 1)
