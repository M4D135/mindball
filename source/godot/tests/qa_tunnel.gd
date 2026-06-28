## DÉTECTEUR DE TRAVERSÉE (tunneling) : joue la campagne (bot) et loggue chaque fois qu'une balle
## FRANCHIT le plan d'un mur plein non franchi SANS être dans le trou → c'est une triche/bug.
## Lancer : Godot --headless --path . --script res://tests/qa_tunnel.gd
extends SceneTree
const Game := preload("res://core/game.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const InputState := preload("res://core/input_state.gd")
const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")

func _initialize() -> void:
	var g := Game.new()
	g.set_seed("RICOCHEY")
	g.enableMultiWalls = true
	g.enableEnemyPaddle = true
	g.start_game(1, 0.0)
	g.lives = 30
	var inp := InputState.new()
	var steps := 0
	var tunnels := 0
	while steps < 500000 and tunnels < 25:
		var pre := []
		for b in g.balls:
			pre.append({"z": b.z, "stuck": b.stuck})
		DemoBot.demo_input(g, inp)
		g.step(C.FIXED_DT, inp)
		steps += 1
		for bi in range(min(pre.size(), g.balls.size())):
			var b = g.balls[bi]
			if pre[bi]["stuck"] or b.stuck:
				continue
			var pz: float = pre[bi]["z"]
			for w in g.gates:
				if w.get("cleared") or w.get("kind") == "multi":
					continue
				var gz: float = w["z"]
				var hwk = w.get("holeW")
				if hwk != null and float(hwk) > 2.0 * float(C.HALF_W) * 0.9:
					continue   # gate déjà ouvert en grand (mur de briques cassé) → légitime
				# la balle a-t-elle franchi gz vers l'avant et est-elle clairement PASSÉE ?
				if pz < gz and b.z > gz + C.BALL_R:
					var gap := Level.gate_gap(w, g.time)
					var thru: bool = abs(b.x - gap["x"]) <= gap["hw"] - C.BALL_R and abs(b.y - gap["y"]) <= gap["hh"] - C.BALL_R
					if not thru:
						tunnels += 1
						print("TUNNEL #%d stage %d : mur kind=%s opaque=%s gz=%.0f | balle z %.0f->%.0f x=%.0f y=%.0f v=%.0f | trou(x=%.0f y=%.0f hw=%.0f hh=%.0f)" % [
							tunnels, g.stage(), str(w.get("kind")), str(w.get("opaque")), gz, pz, b.z, b.x, b.y,
							sqrt(b.vx * b.vx + b.vy * b.vy + b.vz * b.vz), gap["x"], gap["y"], gap["hw"], gap["hh"]])
						break
		if g.status == "win" or g.status == "gameover":
			break
	print("=> %d traversées détectées en %d steps (stage atteint %d)" % [tunnels, steps, g.stage()])
	quit()
