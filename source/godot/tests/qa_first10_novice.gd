## QA hors run-tests : mesure les dix premiers niveaux avec un pilote imparfait.
## Le DemoBot calcule toujours une intention honnête, mais l'adaptateur ajoute une
## latence de réaction, une visée quantifiée et une erreur déterministe.
## Exemple :
## Godot --headless --path . --script res://tests/qa_first10_novice.gd -- \
##   --latency-ms=220 --aim-step=0.08 --noise=0.035 --pad-speed=1800
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const Level := preload("res://core/level.gd")
const InputState := preload("res://core/input_state.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const OfficialLevels := preload("res://core/official_levels.gd")

var _difficulty := 1


func _arg_value(name: String, fallback: String) -> String:
	var prefix := name + "="
	for raw in OS.get_cmdline_user_args():
		var arg := String(raw)
		if arg.begins_with(prefix):
			return arg.substr(prefix.length())
	return fallback


func _level_base(pack: Dictionary, index: int) -> float:
	var z := 0.0
	for i in range(clampi(index, 0, pack["levels"].size())):
		z += float((pack["levels"][i] as Dictionary).get("span", C.STAGE_SPAN))
	return z


func _snapshot(input: InputState) -> Dictionary:
	return {
		"x": input.paddleX,
		"y": input.paddleY,
		"advance": input.advance,
		"fast": input.advanceFast,
		"throttle": input.throttle,
		"launch": input.launch,
	}


func _neutral_command() -> Dictionary:
	return {"x": 0.0, "y": 0.0, "advance": true, "fast": false, "throttle": 0.35, "launch": false}


func _static_report(pack: Dictionary) -> void:
	print("level | span  | gates timed min-clear shift | obstacles moving hazards | powers")
	var dims := {"HALF_W": float(C.HALF_W_PORTRAIT), "HALF_H": float(C.HALF_H_PORTRAIT)}
	for index in range(mini(10, pack["levels"].size())):
		var level: Dictionary = pack["levels"][index]
		var gates: Array = level.get("gates", [])
		var timed := 0
		var min_clear := INF
		var shift := 0.0
		var previous_center := Vector2.ZERO
		var has_previous := false
		for gate in gates:
			var best_opening: Dictionary = {}
			var best_margin := -INF
			for opening in Level.gate_openings(gate, 0.0, dims):
				var margin := minf(float(opening.get("hw", 0.0)), float(opening.get("hh", 0.0))) - C.BALL_R
				if margin > best_margin:
					best_margin = margin
					best_opening = opening
			if not best_opening.is_empty():
				var center := Level.opening_pass_center(best_opening)
				min_clear = minf(min_clear, best_margin)
				if has_previous:
					shift += center.distance_to(previous_center)
				previous_center = center
				has_previous = true
			for hole in gate.get("holes", []):
				if String(hole.get("mode", "fixed")) != "fixed":
					timed += 1
		var obstacles: Array = level.get("obstacles", [])
		var moving := 0
		var hazards := 0
		for obstacle in obstacles:
			if String(obstacle.get("mode", "fixed")) != "fixed":
				moving += 1
			if String(obstacle.get("kind", "")) in ["electric", "guillotine"]:
				hazards += 1
		var powers := PackedStringArray()
		for power in level.get("powerups", []):
			powers.append(String(power.get("kind", "")))
		print("L%02d   | %5.0f | %2d    %2d    %7.1f %5.0f | %2d        %2d       %2d | %s" % [
			index + 1,
			float(level.get("span", C.STAGE_SPAN)),
			gates.size(),
			timed,
			min_clear if min_clear != INF else 0.0,
			shift,
			obstacles.size(),
			moving,
			hazards,
			",".join(powers),
		])


func _detail_report(pack: Dictionary) -> void:
	for index in range(mini(10, pack["levels"].size())):
		var level: Dictionary = pack["levels"][index]
		print("\nL%02d %s" % [index + 1, String(level.get("name", ""))])
		for gate in level.get("gates", []):
			var holes := PackedStringArray()
			for hole in gate.get("holes", []):
				holes.append("%s/%s xy=%.0f,%.0f wh=%.0f,%.0f" % [
					String(hole.get("shape", "rect")),
					String(hole.get("mode", "fixed")),
					float(hole.get("x", 0.0)),
					float(hole.get("y", 0.0)),
					float(hole.get("w", 0.0)),
					float(hole.get("h", 0.0)),
				])
			print("  gate z=%5.0f thick=%3.0f %s" % [float(gate.get("z", 0.0)), float(gate.get("thick", 0.0)), " | ".join(holes)])
		for obstacle in level.get("obstacles", []):
			print("  obs  z=%5.0f %s/%s xy=%.0f,%.0f wh=%.0f,%.0f cass=%s" % [
				float(obstacle.get("z", 0.0)),
				String(obstacle.get("kind", "block")),
				String(obstacle.get("mode", "fixed")),
				float(obstacle.get("x", 0.0)),
				float(obstacle.get("y", 0.0)),
				float(obstacle.get("w", 0.0)),
				float(obstacle.get("h", 0.0)),
				str(obstacle.get("cassable", false)),
			])
		for power in level.get("powerups", []):
			print("  pwr  z=%5.0f %-8s xy=%.0f,%.0f" % [
				float(power.get("z", 0.0)),
				String(power.get("kind", "")),
				float(power.get("x", 0.0)),
				float(power.get("y", 0.0)),
			])


func _apply_imperfect_command(input: InputState, command: Dictionary, step: int, level: int, aim_step: float, noise: float) -> void:
	var x := float(command.get("x", 0.0))
	var y := float(command.get("y", 0.0))
	if aim_step > 0.0:
		x = round(x / aim_step) * aim_step
		y = round(y / aim_step) * aim_step
	# Bruit lent et reproductible : une imprécision de doigt, pas un RNG qui rendrait
	# les comparaisons avant/après impossibles.
	x += sin(float(step) * 0.071 + float(level) * 1.73) * noise
	y += cos(float(step) * 0.053 + float(level) * 2.11) * noise
	input.paddleX = clampf(x, -1.0, 1.0)
	input.paddleY = clampf(y, -1.0, 1.0)
	input.advance = bool(command.get("advance", true))
	input.advanceFast = bool(command.get("fast", false))
	input.throttle = float(command.get("throttle", 0.5))
	input.launch = bool(command.get("launch", false))
	input.restart = false
	input.pauseToggle = false
	input.quit = false
	input.menuStart = 0


func _run_level(pack: Dictionary, index: int, latency_frames: int, aim_step: float, noise: float, max_steps: int) -> Dictionary:
	var game := Game.new()
	game.set_world_size(float(C.HALF_W_PORTRAIT), float(C.HALF_H_PORTRAIT))
	game.set_editor_pack(pack)
	game.infiniteLives = false
	game.difficulty = _difficulty
	game.start_game(1, _level_base(pack, index))
	var ideal := InputState.new()
	var actual := InputState.new()
	var queue: Array[Dictionary] = []
	for _i in range(latency_frames + 1):
		queue.append(_neutral_command())
	var target_stage := index + 2
	var deaths := 0
	var death_z: Array[float] = []
	var steps := 0
	var ready_frames := 0
	while steps < max_steps and String(game.status) not in ["gameover", "win"] and game.stage() < target_stage:
		DemoBot.demo_input(game, ideal)
		queue.append(_snapshot(ideal))
		var delayed: Dictionary = queue.pop_front()
		_apply_imperfect_command(actual, delayed, steps, index + 1, aim_step, noise)
		ready_frames = ready_frames + 1 if String(game.status) == "ready" else 0
		if ready_frames > latency_frames + 240:
			actual.launch = true
		game.step(C.FIXED_DT, actual)
		for event in game.events:
			if String(event.get("type", "")) == "lose":
				deaths += 1
				death_z.append(game.playerZ - _level_base(pack, index))
		steps += 1
	return {
		"level": index + 1,
		"clear": game.stage() >= target_stage or (index == pack["levels"].size() - 1 and String(game.status) == "win"),
		"deaths": deaths,
		"death_z": death_z,
		"steps": steps,
		"seconds": float(steps) * C.FIXED_DT,
		"status": String(game.status),
		"reached": game.stage(),
	}


func _run_sequence(pack: Dictionary, latency_frames: int, aim_step: float, noise: float, max_steps: int, campaign_recovery: bool) -> Dictionary:
	var game := Game.new()
	game.set_world_size(float(C.HALF_W_PORTRAIT), float(C.HALF_H_PORTRAIT))
	game.set_editor_pack(pack)
	game.infiniteLives = false
	game.difficulty = _difficulty
	game.campaignRecovery = campaign_recovery
	game.start_game(1, 0.0)
	var ideal := InputState.new()
	var actual := InputState.new()
	var queue: Array[Dictionary] = []
	for _i in range(latency_frames + 1):
		queue.append(_neutral_command())
	var deaths_by_stage := {}
	var steps := 0
	var ready_frames := 0
	while steps < max_steps and String(game.status) not in ["gameover", "win"] and game.stage() <= 10:
		DemoBot.demo_input(game, ideal)
		queue.append(_snapshot(ideal))
		var delayed: Dictionary = queue.pop_front()
		var stage_before := game.stage()
		_apply_imperfect_command(actual, delayed, steps, stage_before, aim_step, noise)
		ready_frames = ready_frames + 1 if String(game.status) == "ready" else 0
		if ready_frames > latency_frames + 240:
			actual.launch = true
		game.step(C.FIXED_DT, actual)
		for event in game.events:
			if String(event.get("type", "")) == "lose":
				deaths_by_stage[stage_before] = int(deaths_by_stage.get(stage_before, 0)) + 1
		steps += 1
	return {
		"clear": game.stage() > 10,
		"reached": game.stage(),
		"lives": game.lives,
		"status": String(game.status),
		"steps": steps,
		"deaths_by_stage": deaths_by_stage,
	}


func _initialize() -> void:
	var latency_ms := maxi(0, int(_arg_value("--latency-ms", "220")))
	var latency_frames := int(round(float(latency_ms) / (C.FIXED_DT * 1000.0)))
	var aim_step := maxf(0.0, float(_arg_value("--aim-step", "0.08")))
	var noise := maxf(0.0, float(_arg_value("--noise", "0.035")))
	var pad_speed := maxf(100.0, float(_arg_value("--pad-speed", "1800")))
	var max_steps := maxi(1000, int(_arg_value("--steps-per-level", "50000")))
	var sequential := _arg_value("--sequential", "0") == "1"
	var campaign_recovery := _arg_value("--campaign-recovery", "0") == "1"
	_difficulty = clampi(int(_arg_value("--difficulty", "1")), 0, 2)
	var pack := EditorLevel.normalize_pack(OfficialLevels.pack())
	if _arg_value("--report", "0") == "1":
		_static_report(pack)
	elif _arg_value("--report", "0") == "2":
		_detail_report(pack)
	var old_human := DemoBot.human_speed
	var old_avoid := DemoBot.avoid_obstacles
	var old_speed := DemoBot.PAD_HUMAN_SPEED
	DemoBot.human_speed = true
	DemoBot.avoid_obstacles = true
	DemoBot.PAD_HUMAN_SPEED = pad_speed
	print("=== FIRST 10 NOVICE · latency=%dms aim=%.3f noise=%.3f pad=%.0f ===" % [latency_ms, aim_step, noise, pad_speed])
	if sequential:
		var sequence := _run_sequence(pack, latency_frames, aim_step, noise, max_steps * 10, campaign_recovery)
		print("SEQUENCE | %s | reached=%d lives=%d status=%s | deaths=%s | %.1fs" % [
			"CLEAR" if bool(sequence["clear"]) else "FAIL",
			int(sequence["reached"]),
			int(sequence["lives"]),
			String(sequence["status"]),
			str(sequence["deaths_by_stage"]),
			float(sequence["steps"]) * C.FIXED_DT,
		])
		DemoBot.human_speed = old_human
		DemoBot.avoid_obstacles = old_avoid
		DemoBot.PAD_HUMAN_SPEED = old_speed
		quit(0)
		return
	var failures := 0
	var total_deaths := 0
	for index in range(mini(10, pack["levels"].size())):
		var result := _run_level(pack, index, latency_frames, aim_step, noise, max_steps)
		total_deaths += int(result["deaths"])
		if not bool(result["clear"]):
			failures += 1
		print("L%02d | %s | morts=%d z=%s | %5.1fs | reached=%d status=%s" % [
			int(result["level"]),
			"CLEAR" if bool(result["clear"]) else "FAIL ",
			int(result["deaths"]),
			str(result["death_z"]),
			float(result["seconds"]),
			int(result["reached"]),
			String(result["status"]),
		])
	DemoBot.human_speed = old_human
	DemoBot.avoid_obstacles = old_avoid
	DemoBot.PAD_HUMAN_SPEED = old_speed
	print("BILAN first10: fails=%d morts=%d" % [failures, total_deaths])
	quit(0)
