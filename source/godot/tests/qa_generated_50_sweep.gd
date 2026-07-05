## QA lourd hors run-tests: tente chaque niveau GENERATED separement, avec 3 vies, sans infiniteLives.
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const InputState := preload("res://core/input_state.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const OfficialLevels := preload("res://core/official_levels.gd")

func _arg_value(name: String, fallback: String) -> String:
	var prefix := name + "="
	for a in OS.get_cmdline_user_args():
		if String(a).begins_with(prefix):
			return String(a).substr(prefix.length())
	return fallback

func _arg_level_set() -> Dictionary:
	var raw := _arg_value("--only", "")
	var out := {}
	if raw == "":
		return out
	for part in raw.split(",", false):
		var n := int(part.strip_edges())
		if n > 0:
			out[n - 1] = true
	return out

func _level_base(pack: Dictionary, idx: int) -> float:
	var z := 0.0
	for i in range(clampi(idx, 0, pack["levels"].size())):
		z += float((pack["levels"][i] as Dictionary).get("span", C.STAGE_SPAN))
	return z

func _block_desc(g: Game) -> String:
	var best_z := INF
	var desc := "none"
	for w in g.gates:
		if w.get("cleared") or w.get("bossWall") or w.get("brickWall") != null:
			continue
		var dz := float(w["z"]) - g.playerZ
		if dz <= -50.0 or dz > 1800.0 or float(w["z"]) >= best_z:
			continue
		best_z = float(w["z"])
		var holes := PackedStringArray()
		for h in w.get("holes", []):
			holes.append("%s %.0fx%.0f %s" % [str(h.get("shape", "rect")), float(h.get("w", 0.0)), float(h.get("h", 0.0)), str(h.get("mode", "fixed"))])
		desc = "gate dz=%.0f thick=%.0f holes=[%s]" % [dz, float(w.get("thick", 0.0)), ",".join(holes)]
	for o in g.obstacles:
		if o.get("broken") or o.get("boss") != null:
			continue
		var odz := float(o["z"]) - g.playerZ
		if odz <= -50.0 or odz > 1800.0 or float(o["z"]) >= best_z:
			continue
		best_z = float(o["z"])
		desc = "obs dz=%.0f kind=%s mode=%s %.0fx%.0f cassable=%s" % [
			odz, str(o.get("kind", "")), str(o.get("mode", "")), float(o.get("w", 0.0)), float(o.get("h", 0.0)), str(o.get("cassable", false))
		]
	return desc

func _ball_desc(g: Game) -> String:
	if g.balls.is_empty():
		return "no-ball"
	var b = g.balls[0]
	return "ball dz=%.0f xy=(%.0f,%.0f) v=(%.0f,%.0f,%.0f) stuck=%s" % [
		b.z - g.playerZ, b.x, b.y, b.vx, b.vy, b.vz, str(b.stuck)
	]

func _main() -> int:
	var pack := EditorLevel.normalize_pack(OfficialLevels.pack())
	var max_steps := int(_arg_value("--steps-per-level", "70000"))
	var pad_speed := float(_arg_value("--pad-speed", "3200"))
	var old_human := DemoBot.human_speed
	var old_avoid := DemoBot.avoid_obstacles
	var old_speed := DemoBot.PAD_HUMAN_SPEED
	var only := _arg_level_set()
	var verbose := bool(only.size() > 0)
	DemoBot.human_speed = true
	DemoBot.avoid_obstacles = true
	DemoBot.PAD_HUMAN_SPEED = pad_speed
	var failed: Array = []
	for idx in range(pack["levels"].size()):
		if not only.is_empty() and not only.has(idx):
			continue
		var g := Game.new()
		g.set_world_size(float(_arg_value("--world-w", str(C.HALF_W_PORTRAIT))), float(_arg_value("--world-h", str(C.HALF_H_PORTRAIT))))
		g.set_editor_pack(pack)
		g.infiniteLives = false
		g.start_game(1, _level_base(pack, idx))
		var target := idx + 2
		var inp := InputState.new()
		var reached := g.stage()
		var deaths := 0
		var prev_lives := g.lives
		var steps := 0
		var before_block := ""
		var before_ball := ""
		while steps < max_steps:
			DemoBot.demo_input(g, inp)
			before_block = _block_desc(g)
			before_ball = _ball_desc(g)
			g.step(C.FIXED_DT, inp)
			steps += 1
			reached = maxi(reached, g.stage())
			if g.lives < prev_lives:
				deaths += 1
				prev_lives = g.lives
				if verbose:
					print("    death %d: %s | %s | blockT=%.2f z=%.1f" % [deaths, before_block, before_ball, g._blockT, g.playerZ])
			if reached >= target or g.status == "win":
				break
			if g.status == "gameover":
				break
		var ok: bool = reached >= target or (idx == pack["levels"].size() - 1 and g.status == "win")
		if ok:
			print("  ✓ L%02d clear -> stage %d, morts %d, steps %d" % [idx + 1, reached, deaths, steps])
		else:
			var msg := "L%02d fail reached=%d lives=%d status=%s z=%.1f steps=%d deaths=%d" % [
				idx + 1, reached, g.lives, String(g.status), g.playerZ, steps, deaths
			]
			printerr("  ❌ " + msg)
			failed.append(msg)
	DemoBot.human_speed = old_human
	DemoBot.avoid_obstacles = old_avoid
	DemoBot.PAD_HUMAN_SPEED = old_speed
	if failed.is_empty():
		print("✅ GENERATED 50 SWEEP OK")
		return 0
	printerr("❌ GENERATED 50 SWEEP FAIL: %d niveaux" % failed.size())
	return 1

func _initialize() -> void:
	quit(_main())
