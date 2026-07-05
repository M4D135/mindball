## Garde-fou: GENERATED ne doit pas se jouer en tenant tout droit au centre.
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const InputState := preload("res://core/input_state.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const OfficialLevels := preload("res://core/official_levels.gd")

func _initialize() -> void:
	var g := Game.new()
	g.set_editor_pack(EditorLevel.normalize_pack(OfficialLevels.pack()))
	g.infiniteLives = false
	g.start_game(1, 0.0)
	var inp := InputState.new()
	var reached := 1
	for _i in range(60000):
		inp.paddleX = 0.0
		inp.paddleY = 0.0
		inp.throttle = 1.0
		inp.advance = true
		inp.advanceFast = false
		inp.launch = g.status == "ready"
		g.step(C.FIXED_DT, inp)
		reached = maxi(reached, g.stage())
		if g.status == "gameover" or g.status == "win":
			break
	if reached > 1:
		printerr("❌ GENERATED anti-coast fail: tout droit atteint stage %d status=%s z=%.1f" % [reached, String(g.status), g.playerZ])
		quit(1)
	else:
		print("✅ GENERATED ANTI-COAST OK")
		quit(0)
