## QA hors run-tests : cinq runs MODELISES de la démo pour mesurer le pacing des éclats.
## Ce banc ne remplace jamais cinq runs humains. Il donne une baseline reproductible avec
## une latence, une visée et une vitesse de raquette qui s'améliorent progressivement.
##
## Lancer : Godot --headless --path . --script res://tests/qa_cosmetic_economy.gd
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const InputState := preload("res://core/input_state.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const OfficialLevels := preload("res://core/official_levels.gd")
const Progression := preload("res://core/progression.gd")
const Cosmetics := preload("res://core/cosmetics.gd")

const DEMO_STAGE_COUNT := 5
const MAX_STEPS := 300000
const RUN_MODELS := [
	{"label": "DECOUVERTE", "latency_ms": 280, "aim_step": 0.11, "noise": 0.060, "pad_speed": 1500.0},
	{"label": "PRISE EN MAIN", "latency_ms": 240, "aim_step": 0.09, "noise": 0.050, "pad_speed": 1650.0},
	{"label": "APPRENTISSAGE", "latency_ms": 210, "aim_step": 0.075, "noise": 0.042, "pad_speed": 1800.0},
	{"label": "REGULIER", "latency_ms": 180, "aim_step": 0.060, "noise": 0.034, "pad_speed": 2000.0},
	{"label": "A L'AISE", "latency_ms": 150, "aim_step": 0.045, "noise": 0.026, "pad_speed": 2200.0},
]


func _demo_pack() -> Dictionary:
	var pack := OfficialLevels.pack().duplicate(true)
	var source: Array = pack.get("levels", [])
	var levels: Array = []
	for index in range(mini(DEMO_STAGE_COUNT, source.size())):
		levels.append((source[index] as Dictionary).duplicate(true))
	pack["levels"] = levels
	pack["title"] = "Ricochey Episode 1 Demo"
	return EditorLevel.normalize_pack(pack)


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


func _apply_imperfect_command(input: InputState, command: Dictionary, step: int, run_index: int, model: Dictionary) -> void:
	var aim_step := float(model.get("aim_step", 0.0))
	var noise := float(model.get("noise", 0.0))
	var x := float(command.get("x", 0.0))
	var y := float(command.get("y", 0.0))
	if aim_step > 0.0:
		x = round(x / aim_step) * aim_step
		y = round(y / aim_step) * aim_step
	x += sin(float(step) * 0.071 + float(run_index + 1) * 1.73) * noise
	y += cos(float(step) * 0.053 + float(run_index + 1) * 2.11) * noise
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


func _run_demo(pack: Dictionary, run_index: int, model: Dictionary) -> Dictionary:
	var game := Game.new()
	game.set_world_size(float(C.HALF_W_PORTRAIT), float(C.HALF_H_PORTRAIT))
	game.set_editor_pack(pack)
	game.infiniteLives = false
	game.difficulty = 1
	game.campaignRecovery = true
	game.start_game(1, 0.0)
	var ideal := InputState.new()
	var actual := InputState.new()
	var latency_frames := maxi(0, int(round(float(model.get("latency_ms", 0)) / (C.FIXED_DT * 1000.0))))
	var queue: Array[Dictionary] = []
	for _index in range(latency_frames + 1):
		queue.append(_neutral_command())
	var steps := 0
	var deaths := 0
	var ready_frames := 0
	while steps < MAX_STEPS and String(game.status) not in ["gameover", "win"]:
		DemoBot.demo_input(game, ideal)
		queue.append(_snapshot(ideal))
		var delayed: Dictionary = queue.pop_front()
		_apply_imperfect_command(actual, delayed, steps, run_index, model)
		ready_frames = ready_frames + 1 if String(game.status) == "ready" else 0
		if ready_frames > latency_frames + 240:
			actual.launch = true
		game.step(C.FIXED_DT, actual)
		for event in game.events:
			if String((event as Dictionary).get("type", "")) == "lose":
				deaths += 1
		steps += 1
	var reached := clampi(game.stage(), 1, DEMO_STAGE_COUNT)
	return {
		"label": String(model.get("label", "RUN")),
		"clear": String(game.status) == "win",
		"status": String(game.status),
		"stage": reached,
		"score": game.score,
		"walls": game.wallsBroken,
		"deaths": deaths,
		"seconds": snappedf(float(steps) * C.FIXED_DT, 0.1),
		"timeout": steps >= MAX_STEPS,
	}


func _cheapest_locked_price(profile: Dictionary) -> int:
	var cheapest := Progression.MAX_CURRENCY
	for kind in Cosmetics.KINDS:
		for index in range(Cosmetics.catalog(kind).size()):
			if Cosmetics.owned(profile, kind, index):
				continue
			cheapest = mini(cheapest, int(Cosmetics.skin(kind, index).get("price", Progression.MAX_CURRENCY)))
	return 0 if cheapest == Progression.MAX_CURRENCY else cheapest


func _initialize() -> void:
	var pack := _demo_pack()
	var profile := Progression.default_profile()
	var results: Array[Dictionary] = []
	var first_affordable_run := 0
	var old_human := DemoBot.human_speed
	var old_avoid := DemoBot.avoid_obstacles
	var old_speed := DemoBot.PAD_HUMAN_SPEED
	DemoBot.human_speed = true
	DemoBot.avoid_obstacles = true
	print("=== COSMETIC ECONOMY · 5 RUNS MODELISES · AUCUN PLAYTEST HUMAIN ===")
	for index in range(RUN_MODELS.size()):
		var model: Dictionary = RUN_MODELS[index]
		DemoBot.PAD_HUMAN_SPEED = float(model.get("pad_speed", 1800.0))
		var result := _run_demo(pack, index, model)
		var reward := Progression.apply_run(profile, {
			"score": int(result.get("score", 0)),
			"stageReached": int(result.get("stage", 1)),
			"rewardStage": int(result.get("stage", 1)),
			"wallsBroken": int(result.get("walls", 0)),
		})
		result["shards"] = int(reward.get("shards", 0))
		result["xp"] = int(reward.get("xp", 0))
		result["cumulative_shards"] = int(profile.get("shards", 0))
		result["profile_level"] = int(Progression.level_info(float(profile.get("xp", 0))).get("level", 1))
		result["next_price"] = _cheapest_locked_price(profile)
		results.append(result)
		if first_affordable_run == 0 and int(profile.get("shards", 0)) >= int(result["next_price"]):
			first_affordable_run = index + 1
		print("RUN %d %-14s | %s S%d | score=%5d morts=%d | +%d E +%d XP -> %d E NIV%d | %.1fs" % [
			index + 1,
			String(result.get("label", "RUN")),
			"CLEAR" if bool(result.get("clear", false)) else "FAIL ",
			int(result.get("stage", 1)),
			int(result.get("score", 0)),
			int(result.get("deaths", 0)),
			int(result.get("shards", 0)),
			int(result.get("xp", 0)),
			int(result.get("cumulative_shards", 0)),
			int(result.get("profile_level", 1)),
			float(result.get("seconds", 0.0)),
		])
	DemoBot.human_speed = old_human
	DemoBot.avoid_obstacles = old_avoid
	DemoBot.PAD_HUMAN_SPEED = old_speed
	var report := {
		"kind": "modeled_not_human",
		"demo_stages": DEMO_STAGE_COUNT,
		"runs": results,
		"total_shards": int(profile.get("shards", 0)),
		"final_level": int(Progression.level_info(float(profile.get("xp", 0))).get("level", 1)),
		"first_style_price": 150,
		"first_ball_price": 200,
		"first_affordable_run": first_affordable_run,
	}
	print("ECONOMY_JSON " + JSON.stringify(report))
	quit(0)
