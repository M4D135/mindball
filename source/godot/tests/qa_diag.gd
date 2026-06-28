## DIAGNOSTIC DE DIFFICULTÉ — joue les 16 seeds à VITESSE HUMAINE avec beaucoup de vies (pour traverser TOUS
## les stages sans game over) et compte CHAQUE mort par stage / type de porte / cause. But : trouver les vrais
## pics de difficulté (ex. stage 10 "edge"). Lancer : Godot --headless --path . --script res://tests/qa_diag.gd
extends SceneTree
const Game := preload("res://core/game.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const InputState := preload("res://core/input_state.gd")
const C := preload("res://core/constants.gd")

func _initialize() -> void:
	var seeds := ["RICOCHEY", "AMIGA", "LIGHT", "CORRIDOR", "INFOGRAMES", "DAVID",
		"GODOT", "PADDLE", "TUNNEL", "ZCODE", "CODEX", "BOUNCE", "METAL", "ARCADE", "RETRO", "NEON"]
	DemoBot.human_speed = true
	DemoBot.PAD_HUMAN_SPEED = 4200.0   # flick de doigt réaliste
	var by_stage := {}        # stage -> nb morts
	var by_kind := {}         # "edge"/"corner"/... -> nb morts
	var by_cause := {"COINCE": 0, "RATE": 0}
	var edge_dims := {}       # "WxH" des edge mortels -> count
	var rate_miss := []       # distance balle->raquette au moment du RATE (reachability)
	var total_deaths := 0
	var seeds_done := 0
	for seed in seeds:
		var r := _run(seed, by_stage, by_kind, by_cause, edge_dims, rate_miss)
		total_deaths += r["deaths"]
		seeds_done += 1
	print("=== DIAGNOSTIC (16 seeds, vitesse humaine, 99 vies) : %d morts au total ===" % total_deaths)
	print("\n--- MORTS PAR STAGE (pic = difficile) ---")
	var stages := by_stage.keys(); stages.sort()
	for st in stages:
		var n: int = by_stage[st]
		print("  stage %2d : %s (%d)" % [st, "#".repeat(n), n])
	print("\n--- MORTS PAR TYPE DE PORTE ---")
	for k in by_kind:
		print("  %-10s : %d" % [str(k), by_kind[k]])
	print("\n--- CAUSE ---  COINCE=%d  RATE=%d" % [by_cause["COINCE"], by_cause["RATE"]])
	print("\n--- DIMENSIONS DES EDGE MORTELS (WxH -> morts) ---")
	var ed := edge_dims.keys(); ed.sort()
	for d in ed:
		print("  %-10s : %d" % [str(d), edge_dims[d]])
	if rate_miss.size() > 0:
		var s := 0.0
		for m in rate_miss: s += m
		print("\n--- RATE : distance moyenne balle->raquette au loupé = %.0f (BALL_R=%.0f, demi-raquette typique ~%.0f) ---" % [s / rate_miss.size(), C.BALL_R, 90.0])
	quit()

func _run(seed: String, by_stage, by_kind, by_cause, edge_dims, rate_miss) -> Dictionary:
	var g := Game.new()
	g.set_seed(seed)
	g.enableMultiWalls = true
	g.enableEnemyPaddle = true
	g.endless = false
	g.start_game(1, 0.0)
	g.lives = 99
	var inp := InputState.new()
	var deaths := 0
	var prev_lives: int = g.lives
	var steps := 0
	while steps < 1400000:
		DemoBot.demo_input(g, inp)
		var p_block: float = g._blockT
		# mur le plus proche devant (pour étiqueter la mort)
		var bw_z := INF
		var wk := "?"; var wdim := "?"
		for w in g.gates:
			if w.get("cleared") or w.get("bossWall") or w["z"] <= g.playerZ or w["z"] - g.playerZ > 1600.0:
				continue
			if w["z"] < bw_z:
				bw_z = w["z"]
				wk = str(w.get("kind")) if w.get("kind") != null else ("brick" if w.get("brickWall") != null else "gate")
				wdim = "%dx%d" % [int(w.get("holeW", 0)), int(w.get("holeH", 0))]
		# position balle la plus en danger (proche/derrière la raquette)
		var miss_d := -1.0
		for b in g.balls:
			if not b.stuck and b.z <= g.playerZ + 4.0 * C.BALL_R:
				miss_d = sqrt((b.x - g.paddle.x) * (b.x - g.paddle.x) + (b.y - g.paddle.y) * (b.y - g.paddle.y))
		g.step(C.FIXED_DT, inp)
		steps += 1
		if g.lives < prev_lives:
			deaths += 1
			prev_lives = g.lives
			var st: int = g.stage()
			by_stage[st] = int(by_stage.get(st, 0)) + 1
			by_kind[wk] = int(by_kind.get(wk, 0)) + 1
			var cause := "COINCE" if p_block > 3.0 else "RATE"
			by_cause[cause] = int(by_cause[cause]) + 1
			if wk == "edge":
				edge_dims[wdim] = int(edge_dims.get(wdim, 0)) + 1
			if cause == "RATE" and miss_d >= 0.0:
				rate_miss.append(miss_d)
		if g.status == "win" or g.status == "gameover":
			break
	return {"deaths": deaths, "max_stage": g.stage()}
