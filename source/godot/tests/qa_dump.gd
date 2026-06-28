## Dump COMPLET du gate où le bot reste BLOQUÉ (on simule jusqu'au blocage, puis on inspecte le gate
## qui cape la progression). Donne les params exacts (type, opaque, taille, mouvement) pour analyse.
## Lancer : Godot --headless --path . --script res://tests/qa_dump.gd
extends SceneTree

const Game := preload("res://core/game.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const InputState := preload("res://core/input_state.gd")
const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")

func _initialize() -> void:
	var stages := [4, 14, 16, 17, 23, 29, 31, 34, 36, 45, 46, 48]
	for stage in stages:
		var g := Game.new()
		g.set_seed("RICOCHEY")
		g.enableMultiWalls = true
		g.enableEnemyPaddle = true
		g.start_game(1, float(stage - 1) * C.STAGE_SPAN)
		g.lives = 12
		var inp := InputState.new()
		var start_stage: int = g.stage()
		var steps := 0
		# simule jusqu'à blocage (le joueur n'avance plus depuis un moment) ou 60 s
		var stuck_t := 0.0
		var last_pz: float = g.playerZ
		while steps < int(60.0 / C.FIXED_DT):
			DemoBot.demo_input(g, inp)
			g.step(C.FIXED_DT, inp)
			steps += 1
			if g.stage() > start_stage or g.status == "gameover":
				break
			if absf(g.playerZ - last_pz) < 1.0:
				stuck_t += C.FIXED_DT
			else:
				stuck_t = 0.0
				last_pz = g.playerZ
			if stuck_t > 6.0:
				break
		# gate qui cape la progression (1er non franchi devant)
		var bw = null
		var bz := INF
		for w in g.gates:
			if w.get("cleared") or w.get("bossWall") or w["z"] <= g.playerZ or w["z"] - g.playerZ > 3000.0:
				continue
			if w["z"] < bz:
				bz = w["z"]
				bw = w
		if bw == null:
			print("S%02d : débloqué (avancé jusqu'à stage %d)" % [stage, g.stage()])
			continue
		var g0 := Level.gate_gap(bw, g.time)
		var g1 := Level.gate_gap(bw, g.time + 0.4)
		var g2 := Level.gate_gap(bw, g.time + 0.8)
		print("S%02d kind=%s opaque=%s holeW=%s holeH=%s axis=%s period=%s amp=%s phase=%s | trou_centre(x,y)@t=%.0f,%.0f @+0.4=%.0f,%.0f @+0.8=%.0f,%.0f demi(hw,hh)=%.0f,%.0f | balleV=%.0f stuck=%.1fs" % [
			stage, str(bw.get("kind")), str(bw.get("opaque")),
			str(bw.get("holeW")), str(bw.get("holeH")), str(bw.get("axis")), str(bw.get("period")), str(bw.get("amp")), str(bw.get("phase")),
			g0["x"], g0["y"], g1["x"], g1["y"], g2["x"], g2["y"], g0["hw"], g0["hh"],
			(sqrt(g.balls[0].vx*g.balls[0].vx + g.balls[0].vy*g.balls[0].vy + g.balls[0].vz*g.balls[0].vz) if g.balls.size()>0 else 0.0), stuck_t])
	quit()
