## TEST MULTI-SEED — joue la campagne complète (bot HONNÊTE, 3 vies, zéro triche) sur plein de seeds.
## Chaque seed = des niveaux différents → on voit où le jeu fait perdre/bloquer (pas de triche, on perd
## parfois, c'est le but). Reporte par seed : WIN/GAMEOVER, stage max, morts, cause + gate du dernier échec.
## Lancer : Godot --headless --path . --script res://tests/qa_multiseed.gd
extends SceneTree

const Game := preload("res://core/game.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const InputState := preload("res://core/input_state.gd")
const C := preload("res://core/constants.gd")

func _initialize() -> void:
	var seeds := ["RICOCHEY", "AMIGA", "LIGHT", "CORRIDOR", "INFOGRAMES", "DAVID",
		"GODOT", "PADDLE", "TUNNEL", "ZCODE", "CODEX", "BOUNCE", "METAL", "ARCADE", "RETRO", "NEON"]
	DemoBot.human_speed = true   # raquette à VITESSE HUMAINE → le bot rate parfois et PERD (test réaliste)
	print("=== TEST MULTI-SEED (bot honnête, VITESSE HUMAINE, 3 vies) ===")
	var wins := 0
	for seed in seeds:
		var r := _run(seed)
		if r["win"]:
			wins += 1
		print("%-12s | %-8s | stage_max=%2d | morts=%d | %s" % [seed, ("WIN" if r["win"] else "GAMEOVER"), r["max_stage"], r["deaths"], r["last_fail"]])
	print("\n=> %d/%d seeds gagnées honnêtement" % [wins, seeds.size()])
	quit()

func _run(seed: String) -> Dictionary:
	var g := Game.new()
	g.set_seed(seed)
	g.enableMultiWalls = true
	g.enableEnemyPaddle = true
	g.endless = false
	g.start_game(1, 0.0)
	var inp := InputState.new()
	var max_stage := 1
	var deaths := 0
	var prev_lives: int = g.lives
	var steps := 0
	var last_fail := "-"
	while steps < 900000:
		DemoBot.demo_input(g, inp)
		var p_block: float = g._blockT
		var wall_desc := "?"
		var bw_z := INF
		for w in g.gates:
			if w.get("cleared") or w.get("bossWall") or w["z"] <= g.playerZ or w["z"] - g.playerZ > 2000.0:
				continue
			if w["z"] < bw_z:
				bw_z = w["z"]
				var opq: String = " OPAQUE" if w.get("opaque") else ""
				wall_desc = "%s%s %sx%s" % [str(w.get("kind")), opq, str(int(w.get("holeW", 0))), str(int(w.get("holeH", 0)))]
		g.step(C.FIXED_DT, inp)
		steps += 1
		max_stage = maxi(max_stage, g.stage())
		if g.lives < prev_lives:
			deaths += 1
			prev_lives = g.lives
			last_fail = "stage %d %s [%s]" % [g.stage(), ("COINCE" if p_block > 3.0 else "RATE"), wall_desc]
		if g.status == "win":
			return {"win": true, "max_stage": g.stage(), "deaths": deaths, "last_fail": last_fail}
		if g.status == "gameover":
			return {"win": false, "max_stage": max_stage, "deaths": deaths, "last_fail": last_fail}
	return {"win": false, "max_stage": max_stage, "deaths": deaths, "last_fail": "timeout " + last_fail}
