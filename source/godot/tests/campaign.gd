## Partie COMPLÈTE pilotée par le bot, 3 vies, SANS triche (pas d'infiniteLives), comme sur le tel
## (multi-cartes + paddle ennemi actifs, campagne finie). Diagnostique CHAQUE mort (raté vs coincé).
## Lancer : Godot --headless --path . --script res://tests/campaign.gd
extends SceneTree

const Game := preload("res://core/game.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const InputState := preload("res://core/input_state.gd")
const C := preload("res://core/constants.gd")

func _initialize() -> void:
	var g := Game.new()
	g.set_seed("RICOCHEY")
	g.enableMultiWalls = true
	g.enableEnemyPaddle = true
	g.endless = false
	g.start_game(1, 0.0)
	var inp := InputState.new()
	var max_stage := 1
	var deaths := 0
	var prev_lives := g.lives
	var steps := 0
	var max_steps := 1500000
	# instrumentation : état de la frame PRÉCÉDENTE pour classifier la mort
	var p_block := 0.0
	var p_spd := 0.0
	var p_hw := 0.0
	var p_dz := 0.0
	var p_wall := "?"
	while steps < max_steps:
		DemoBot.demo_input(g, inp)
		# snapshot pré-step
		p_block = g._blockT
		if g.balls.size() > 0:
			var b = g.balls[0]
			p_spd = sqrt(b.vx * b.vx + b.vy * b.vy + b.vz * b.vz)
			p_dz = b.z - g.playerZ
		p_hw = g.paddle.eff_hw()
		# mur bloquant : 1er gate non franchi devant
		p_wall = "?"
		var bw_z := INF
		for w in g.gates:
			if w.get("cleared") or w.get("bossWall") or w["z"] <= g.playerZ or w["z"] - g.playerZ > 2000.0:
				continue
			if w["z"] < bw_z:
				bw_z = w["z"]
				var opq = " OPAQUE" if w.get("opaque") else ""
				var hw0 = w.get("holeW")
				var hh0 = w.get("holeH")
				p_wall = "%s%s trou=%sx%s" % [str(w.get("kind")), opq, str(int(hw0)) if hw0 != null else "?", str(int(hh0)) if hh0 != null else "?"]
		g.step(C.FIXED_DT, inp)
		steps += 1
		max_stage = maxi(max_stage, g.stage())
		if g.lives < prev_lives:
			deaths += 1
			prev_lives = g.lives
			var cause = "COINCÉ mur" if p_block > 3.0 else "RATÉ catch"
			print("  † mort #%d stage %d — %s [%s] | balle v=%.0f dz=%.0f | raquette hw=%.0f" % [deaths, g.stage(), cause, p_wall, p_spd, p_dz, p_hw])
		if g.status == "win":
			print("🏆 WIN — stage %d, score %d, vies restantes %d, morts %d, %d steps" % [g.stage(), g.score, g.lives, deaths, steps])
			quit(); return
		if g.status == "gameover":
			print("💀 GAME OVER — stage atteint %d (max %d), score %d, morts %d, %d steps" % [g.stage(), max_stage, g.score, deaths, steps])
			quit(); return
	print("⏱️ timeout — max_stage %d, status %s, vies %d, morts %d" % [max_stage, g.status, g.lives, deaths])
	quit()
