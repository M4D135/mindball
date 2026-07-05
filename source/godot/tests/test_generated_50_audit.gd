## Garde-fou rapide: le pack GENERATED 50 doit rester varie, lisible et structurellement jouable.
extends SceneTree

const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const OfficialLevels := preload("res://core/official_levels.gd")

var _ok := true

func _fail(msg: String) -> void:
	_ok = false
	printerr("  ❌ " + msg)

func _mark(dict: Dictionary, key) -> void:
	dict[String(key)] = true

func _opening_is_passable(g: Dictionary, dims: Dictionary) -> bool:
	for ts in [0.0, 0.35, 0.7, 1.2, 1.8, 2.6, 3.5, 4.7, 6.1, 7.4]:
		for op in Level.gate_openings(g, float(ts), dims):
			var pc: Vector2 = Level.opening_pass_center(op)
			if Level.opening_admits(op, pc.x, pc.y, C.BALL_R + 3.0):
				return true
	return false

func _audit_pack(pack: Dictionary) -> void:
	var floors := {}
	var lights := {}
	var hole_shapes := {}
	var obstacle_shapes := {}
	var power_kinds := {}
	var custom_colors := 0
	var moving := 0
	var solids := 0
	var hazards := 0
	var magnets := 0
	var finishes := 0
	var min_gap := INF
	var max_span := 0.0
	var min_span := INF
	var dims := {"HALF_W": float(C.HALF_W_PORTRAIT), "HALF_H": float(C.HALF_H_PORTRAIT)}
	for i in range(pack["levels"].size()):
		var l: Dictionary = pack["levels"][i]
		var span := float(l.get("span", C.STAGE_SPAN))
		min_span = minf(min_span, span)
		max_span = maxf(max_span, span)
		var theme: Dictionary = l.get("theme", {})
		_mark(floors, theme.get("floor", ""))
		_mark(lights, theme.get("light", ""))
		var gates: Array = l.get("gates", [])
		if gates.is_empty():
			_fail("level %02d sans mur" % [i + 1])
		var prev_z := -INF
		for g in gates:
			var gz := float(g.get("z", 0.0))
			if gz < 650.0:
				_fail("level %02d mur trop proche du depart z=%.1f" % [i + 1, gz])
			if gz > span - 350.0:
				_fail("level %02d mur trop proche de la sortie z=%.1f span=%.1f" % [i + 1, gz, span])
			if gz <= prev_z:
				_fail("level %02d murs non tries" % [i + 1])
			if prev_z != -INF:
				min_gap = minf(min_gap, gz - prev_z)
			prev_z = gz
			if not _opening_is_passable(g, dims):
				_fail("level %02d mur z=%.1f sans ouverture assez large" % [i + 1, gz])
			if String(g.get("color", "")) != "":
				custom_colors += 1
			for h in g.get("holes", []):
				_mark(hole_shapes, h.get("shape", "rect"))
				if String(h.get("mode", "fixed")) != "fixed":
					moving += 1
		for o in l.get("obstacles", []):
			var oz := float(o.get("z", 0.0))
			if oz < 950.0:
				_fail("level %02d obstacle trop proche du depart z=%.1f" % [i + 1, oz])
			if oz > span - 250.0:
				_fail("level %02d obstacle trop proche de la sortie z=%.1f span=%.1f" % [i + 1, oz, span])
			if String(o.get("mode", "fixed")) != "fixed":
				moving += 1
			if String(o.get("shape", "")) != "":
				_mark(obstacle_shapes, o.get("shape", "box"))
			if String(o.get("color", "")) != "":
				custom_colors += 1
			if not bool(o.get("cassable", false)) and String(o.get("kind", "block")) == "block":
				solids += 1
			if String(o.get("kind", "")) in ["electric", "guillotine"]:
				hazards += 1
		for p in l.get("powerups", []):
			_mark(power_kinds, p.get("kind", ""))
		magnets += int(l.get("magnets", []).size())
		finishes += int(l.get("finishes", []).size())
	if floors.size() < 5:
		_fail("pas assez de types de sol (%d)" % floors.size())
	if lights.size() < 3:
		_fail("pas assez de lumieres (%d)" % lights.size())
	if hole_shapes.size() < 4:
		_fail("pas assez de formes de trous (%d)" % hole_shapes.size())
	if obstacle_shapes.size() < 4:
		_fail("pas assez de formes d'obstacles (%d)" % obstacle_shapes.size())
	if power_kinds.size() < 8:
		_fail("pas assez de powerups differents (%d)" % power_kinds.size())
	if custom_colors < 35:
		_fail("pas assez de couleurs custom (%d)" % custom_colors)
	if moving < 120:
		_fail("pas assez de mouvement/dynamisme (%d)" % moving)
	if solids < 60:
		_fail("pas assez de solides non cassables (%d)" % solids)
	if hazards < 10:
		_fail("pas assez de hazards (%d)" % hazards)
	if magnets < 10:
		_fail("pas assez d'aimants (%d)" % magnets)
	if finishes != 1:
		_fail("arrivee finale attendue 1, trouvee %d" % finishes)
	if min_gap < 900.0:
		_fail("deux murs trop proches: %.1f" % min_gap)
	if max_span - min_span < 3500.0:
		_fail("spans pas assez varies min=%.1f max=%.1f" % [min_span, max_span])
	if _ok:
		print("  ✓ diversite: floors=%d lights=%d holes=%d shapes=%d powers=%d colors=%d moving=%d magnets=%d" % [
			floors.size(), lights.size(), hole_shapes.size(), obstacle_shapes.size(), power_kinds.size(), custom_colors, moving, magnets
		])

func _initialize() -> void:
	var pack := EditorLevel.normalize_pack(OfficialLevels.pack())
	if int(pack["levels"].size()) != 50:
		_fail("50 niveaux attendus, trouves %d" % int(pack["levels"].size()))
	else:
		_audit_pack(pack)
	if _ok:
		print("✅ GENERATED 50 AUDIT OK")
	else:
		printerr("❌ GENERATED 50 AUDIT FAIL")
	quit(0 if _ok else 1)
