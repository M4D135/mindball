## BALAYAGE QA — teste CHAQUE stage en isolation avec le bot HONNÊTE (zéro triche).
## But : trouver les endroits BLOQUANTS / TROP DURS / BUGGÉS et les SIGNALER (pas tricher pour gagner).
## Pour chaque stage : démarre dessus, 12 vies de budget, joue jusqu'à franchir le stage,
## game over, ou timeout. Reporte : franchi ? nb de morts, cause, type de mur bloquant.
## Lancer : Godot --headless --path . --script res://tests/qa_sweep.gd
extends SceneTree

const Game := preload("res://core/game.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const InputState := preload("res://core/input_state.gd")
const C := preload("res://core/constants.gd")

func _initialize() -> void:
	print("=== BALAYAGE QA (bot honnête, sans triche) ===")
	print("stage | verdict | morts | cause       | mur bloquant")
	var problems: Array = []
	for stage in range(1, 51):
		var r := _sweep_stage(stage)
		var tag: String = "FRANCHI" if r["cleared"] else ("BLOQUÉ " if r["status"] == "timeout" else "GAMEOVER")
		print("S%02d   | %s | %2d   | %-11s | %s" % [stage, tag, r["deaths"], r["cause"], r["wall"]])
		if not r["cleared"] or r["deaths"] >= 3:
			problems.append(r)
	print("\n=== SPOTS À PROBLÈME (non franchi en 70 s OU ≥3 morts) ===")
	if problems.is_empty():
		print("aucun — tous les stages franchis proprement")
	for r in problems:
		var v: String = "FRANCHI" if r["cleared"] else r["status"]
		print("STAGE %d : %s, %d morts, cause=%s, mur=%s" % [r["stage"], v, r["deaths"], r["cause"], r["wall"]])
	quit()

func _sweep_stage(stage: int) -> Dictionary:
	var g := Game.new()
	g.set_seed("RICOCHEY")
	g.enableMultiWalls = true
	g.enableEnemyPaddle = true
	g.endless = false
	g.start_game(1, float(stage - 1) * C.STAGE_SPAN)
	g.lives = 12   # budget d'observation (mesurer la difficulté), PAS de l'invincibilité
	var inp := InputState.new()
	var start_stage: int = g.stage()
	var deaths := 0
	var prev_lives: int = g.lives
	var steps := 0
	var max_steps := int(70.0 / C.FIXED_DT)   # 70 s de jeu max par stage
	var cause := "-"
	var wall := "?"
	while steps < max_steps:
		DemoBot.demo_input(g, inp)
		var p_block: float = g._blockT
		var bw_z := INF
		for w in g.gates:
			if w.get("cleared") or w.get("bossWall") or w.get("brickWall") != null or w["z"] <= g.playerZ or w["z"] - g.playerZ > 2000.0:
				continue
			if w["z"] < bw_z:
				bw_z = w["z"]
				var opq: String = " OPAQUE" if w.get("opaque") else ""
				var hw0 = w.get("holeW")
				var hh0 = w.get("holeH")
				wall = "%s%s %sx%s" % [str(w.get("kind")), opq, str(int(hw0)) if hw0 != null else "?", str(int(hh0)) if hh0 != null else "?"]
		g.step(C.FIXED_DT, inp)
		steps += 1
		if g.lives < prev_lives:
			deaths += 1
			prev_lives = g.lives
			cause = "COINCE" if p_block > 3.0 else "RATE catch"
		if g.stage() > start_stage:
			return {"stage": stage, "cleared": true, "deaths": deaths, "cause": cause, "wall": wall, "status": "clear"}
		if g.status == "gameover":
			return {"stage": stage, "cleared": false, "deaths": deaths, "cause": cause, "wall": wall, "status": "gameover"}
	return {"stage": stage, "cleared": false, "deaths": deaths, "cause": cause, "wall": wall, "status": "timeout"}
