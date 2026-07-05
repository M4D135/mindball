## Garde-fou du pack GENERATED 50 embarqué.
## Vérifie le chargement, la passabilité structurelle des murs et un run bot court.
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const Level := preload("res://core/level.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const InputState := preload("res://core/input_state.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const OfficialLevels := preload("res://core/official_levels.gd")

var _ok := true

func _fail(msg: String) -> void:
	_ok = false
	printerr("  ❌ " + msg)

func _structural_passability(pack: Dictionary) -> void:
	var dims := {"HALF_W": float(C.HALF_W_PORTRAIT), "HALF_H": float(C.HALF_H_PORTRAIT)}
	var finish_count := 0
	var gates_checked := 0
	for i in range(pack["levels"].size()):
		var chunk: Dictionary = EditorLevel.level_to_chunk(pack["levels"][i], i, dims)
		finish_count += chunk.get("finishes", []).size()
		for g in chunk["gates"]:
			gates_checked += 1
			if g.get("kind") == "multi":
				continue
			var passable := false
			for ts in [0.0, 0.6, 1.2, 2.0, 3.1, 4.4, 5.8, 7.0]:
				for op in Level.gate_openings(g, float(ts), dims):
					var pc: Vector2 = Level.opening_pass_center(op)
					if Level.opening_admits(op, pc.x, pc.y, C.BALL_R + 2.0):
						passable = true
						break
				if passable:
					break
			if not passable:
				_fail("generated level %02d gate z=%.1f sans ouverture franchissable" % [i + 1, float(g["z"])])
				return
	if finish_count != 1:
		_fail("official finish attendu 1, trouve %d" % finish_count)
	else:
		print("  ✓ %d murs generated checks + arrivee finale OK" % gates_checked)

func _bot_smoke(pack: Dictionary) -> void:
	var g := Game.new()
	g.set_editor_pack(pack)
	g.infiniteLives = false
	g.start_game(1, 0.0)
	var inp := InputState.new()
	var reached := 1
	for i in range(180000):
		DemoBot.demo_input(g, inp)
		g.step(C.FIXED_DT, inp)
		reached = g.stage()
		if reached >= 5:
			break
		if g.status == "win":
			break
	if reached < 5:
		_fail("bot generated bloque au stage %d (cible smoke stage 5)" % reached)
	else:
		print("  ✓ bot generated atteint le stage %d sans infiniteLives" % reached)

func _initialize() -> void:
	var pack := EditorLevel.normalize_pack(OfficialLevels.pack())
	if pack["levels"].size() != 50:
		_fail("generated level count attendu 50, trouve %d" % pack["levels"].size())
	else:
		print("  ✓ generated pack charge: %d niveaux" % pack["levels"].size())
	_structural_passability(pack)
	_bot_smoke(pack)
	if _ok:
		print("✅ GENERATED CAMPAIGN OK")
	else:
		printerr("❌ GENERATED CAMPAIGN FAIL")
	quit(0 if _ok else 1)
