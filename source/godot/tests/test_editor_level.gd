extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const EditorLevel := preload("res://core/editor_level.gd")

var ok := true

func _fail(msg: String) -> void:
	ok = false
	printerr("  ❌ " + msg)

func _initialize() -> void:
	var pack := EditorLevel.default_pack()
	pack["levels"][0]["theme"]["hue"] = 0.12
	pack["levels"][0]["theme"]["rainbow"] = true
	pack["levels"][0]["theme"]["floor"] = "disco"
	pack["levels"][0]["gates"].append({
		"id": "test_gate",
		"z": 1800.0,
		"holeX": 90.0,
		"holeY": -70.0,
		"holeW": 260.0,
		"holeH": 210.0,
		"mode": "slider",
		"axis": "y",
		"period": 2.0,
		"amp": 120.0,
		"phase": 0.4,
		"opaque": true,
	})
	pack["levels"][0]["obstacles"].append({
		"id": "test_obs",
		"z": 2300.0,
		"x": -120.0,
		"y": 80.0,
		"w": 160.0,
		"h": 150.0,
		"kind": "electric",
		"mode": "move_x",
		"amp": 90.0,
		"speed": 1.7,
	})
	pack = EditorLevel.normalize_pack(pack)
	var chunk := EditorLevel.level_to_chunk(pack["levels"][0], 0, {"HALF_W": C.HALF_W_PORTRAIT, "HALF_H": C.HALF_H_PORTRAIT})
	if chunk["gates"].size() < 1:
		_fail("chunk editeur sans gate attendu")
	if chunk["obstacles"].size() < 1:
		_fail("chunk editeur sans obstacle attendu")
	var last_gate: Dictionary = chunk["gates"][chunk["gates"].size() - 1]
	# le dynamique est désormais porté par l'OUVERTURE (holes[0]) ; le gate reste kind "hole" + opaque
	var lh: Dictionary = last_gate["holes"][0]
	if lh["kind"] != "slide" or lh["axis"] != "y" or last_gate["opaque"] != true:
		_fail("gate slider mal converti: %s" % str(last_gate))
	var last_ob: Dictionary = chunk["obstacles"][chunk["obstacles"].size() - 1]
	if not last_ob.get("electric") or last_ob["axis"] != "x":
		_fail("obstacle electrique mobile mal converti: %s" % str(last_ob))
	var g := Game.new()
	g.set_editor_pack(pack)
	g.start_game(1, 0.0)
	g.ensure_field()
	if g.gates.size() != chunk["gates"].size():
		_fail("Game n'utilise pas le chunk editeur (%d vs %d)" % [g.gates.size(), chunk["gates"].size()])
	var th = g.editor_theme()
	if th == null or not th["rainbow"] or th["floor"] != "disco" or absf(float(th["hue"]) - 0.12) > 0.0001:
		_fail("theme editeur non expose au runtime")
	print("✅ EDITOR LEVEL GODOT OK" if ok else "❌ EDITOR LEVEL GODOT FAIL")
	quit(0 if ok else 1)
