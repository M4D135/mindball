## QA hors run-tests: avance tout droit, raquette au centre, aucune correction de balle.
## Sert a verifier que le pack GENERATED ne se termine pas en "hold forward".
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const InputState := preload("res://core/input_state.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const OfficialLevels := preload("res://core/official_levels.gd")

func _arg_value(name: String, fallback: String) -> String:
	var prefix := name + "="
	for a in OS.get_cmdline_user_args():
		if String(a).begins_with(prefix):
			return String(a).substr(prefix.length())
	return fallback

func _initialize() -> void:
	var g := Game.new()
	g.set_editor_pack(EditorLevel.normalize_pack(OfficialLevels.pack()))
	g.infiniteLives = false
	g.start_game(1, 0.0)
	var inp := InputState.new()
	var max_steps := int(_arg_value("--max-steps", "50000"))
	var throttle := float(_arg_value("--throttle", "1.0"))
	var reached := 1
	for _i in range(max_steps):
		inp.paddleX = 0.0
		inp.paddleY = 0.0
		inp.throttle = throttle
		inp.advance = throttle > 0.0
		inp.advanceFast = throttle > 1.05
		inp.launch = g.status == "ready"
		g.step(C.FIXED_DT, inp)
		reached = maxi(reached, g.stage())
		if g.status == "gameover" or g.status == "win":
			break
	print("STRAIGHT reached=%d status=%s z=%.1f lives=%d score=%d" % [reached, String(g.status), g.playerZ, g.lives, g.score])
	quit(0)
