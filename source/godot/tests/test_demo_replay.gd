## Garde-fou: le mode démo lit une cassette d'inputs et traverse le stage 3 sans bot live.
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const InputState := preload("res://core/input_state.gd")
const DemoReplay := preload("res://core/demo_replay.gd")
const OfficialLevels := preload("res://core/official_levels.gd")
const EditorLevel := preload("res://core/editor_level.gd")

func _initialize() -> void:
	var widths := [640.0, 720.0]
	for w in widths:
		var g := Game.new()
		g.set_world_size(w, float(C.HALF_H_PORTRAIT))
		g.set_editor_pack(EditorLevel.normalize_pack(OfficialLevels.pack()))
		g.infiniteLives = false
		g.start_game(1, 0.0)
		var replay := DemoReplay.new()
		var inp := InputState.new()
		var reached := 1
		var ran := 0
		var losses := 0
		var filled := true
		var target := maxi(4, replay.target_stage(g))
		for _i in range(900000):
			ran = _i
			if not replay.fill_input(g, inp, C.FIXED_DT):
				filled = false
				break
			g.step(C.FIXED_DT, inp)
			for ev in g.events:
				if String(ev.get("type", "")) == "lose":
					losses += 1
			reached = maxi(reached, g.stage())
			if String(g.status) == "win" or reached >= target:
				break
		if losses > 0 or (String(g.status) != "win" and reached < target):
			printerr("❌ DEMO REPLAY width %.1f fail stage %d/%d z %.1f status %s ran %d filled %s losses %d" % [w, reached, target, g.playerZ, g.status, ran, str(filled), losses])
			quit(1)
			return
	print("✅ DEMO REPLAY OK multi-width zéro perte")
	quit(0)
