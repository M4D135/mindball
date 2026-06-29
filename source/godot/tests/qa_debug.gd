## Debug d'UN stage bloquant : pourquoi la balle ne franchit pas ? On loggue les croisements de la balle
## sur le gate qui cape, + l'état (cap, balle, paddle ennemi). Lancer :
## Godot --headless --path . --script res://tests/qa_debug.gd -- STAGE
extends SceneTree
const Game := preload("res://core/game.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const InputState := preload("res://core/input_state.gd")
const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")

func _initialize() -> void:
	var stage := 23
	for a in OS.get_cmdline_user_args():
		if a.is_valid_int(): stage = a.to_int()
	var g := Game.new()
	g.set_seed("RICOCHEY")
	g.enableMultiWalls = true
	g.enableEnemyPaddle = true
	g.start_game(1, float(stage - 1) * C.STAGE_SPAN)
	g.lives = 12
	var inp := InputState.new()
	var start_stage: int = g.stage()
	var steps := 0
	var crossings := 0
	var prev_bz := {}
	print("== DEBUG stage %d (enemyPaddle=%s) ==" % [stage, g.enableEnemyPaddle])
	while steps < int(20.0 / C.FIXED_DT):
		DemoBot.demo_input(g, inp)
		# gate qui cape
		var capw = null; var cz := INF
		for w in g.gates:
			if w.get("cleared") or w.get("bossWall") or w.get("brickWall") != null or w["z"] <= g.playerZ or w["z"] - g.playerZ > 3000.0: continue
			if w["z"] < cz: cz = w["z"]; capw = w
		g.step(C.FIXED_DT, inp)
		steps += 1
		# log croisement du gate capant par la balle
		if capw != null and g.balls.size() > 0:
			var b = g.balls[0]
			if not b.stuck:
				var gp := Level.gate_gap(capw, g.time)
				var through_x: bool = abs(b.x - gp["x"]) <= gp["hw"] - C.BALL_R
				var through_y: bool = abs(b.y - gp["y"]) <= gp["hh"] - C.BALL_R
				var was = prev_bz.get("z", b.z)
				var crossed = (was < capw["z"] and b.z >= capw["z"]) or (was > capw["z"] and b.z <= capw["z"])
				if crossed and crossings < 30:
					crossings += 1
					print("  cross#%d t=%.1f balle(x=%.0f y=%.0f vz=%.0f) gap(x=%.0f y=%.0f hw=%.0f hh=%.0f) through_x=%s through_y=%s kind=%s" % [
						crossings, g.time, b.x, b.y, b.vz, gp["x"], gp["y"], gp["hw"], gp["hh"], through_x, through_y, str(capw.get("kind"))])
				prev_bz["z"] = b.z
		if steps % 120 == 0:
			var pz := g.playerZ
			var capdz := (cz - pz) if cz != INF else -1.0
			var info := ""
			if capw != null:
				var gp := Level.gate_gap(capw, g.time)
				info = " || CAP kind=%s opaque=%s gap(x=%.0f y=%.0f hw=%.0f hh=%.0f)" % [str(capw.get("kind")), str(capw.get("opaque")), gp["x"], gp["y"], gp["hw"], gp["hh"]]
				if g.balls.size() > 0:
					var b = g.balls[0]
					info += " | balle(x=%.0f y=%.0f vx=%.0f vy=%.0f vz=%.0f stuck=%s)" % [b.x, b.y, b.vx, b.vy, b.vz, b.stuck]
			print("  t=%.0fs stage=%d pZ=%.0f cap_dz=%.0f lives=%d%s" % [g.time, g.stage(), pz, capdz, g.lives, info])
		if steps == int(15.0 / C.FIXED_DT):
			print("  --- ZONE devant le joueur (pZ=%.0f) à t=15s ---" % g.playerZ)
			print("  enemyActive=%s enemyZ=%.0f (dz=%.0f)" % [g.enemyActive, g.enemyZ, g.enemyZ - g.playerZ])
			for w in g.gates:
				var dz: float = w["z"] - g.playerZ
				if dz > -20.0 and dz < 350.0:
					var gp := Level.gate_gap(w, g.time)
					print("    GATE dz=%.0f kind=%s cleared=%s gap(x=%.0f y=%.0f hw=%.0f hh=%.0f)" % [dz, str(w.get("kind")), str(w.get("cleared")), gp["x"], gp["y"], gp["hw"], gp["hh"]])
			for o in g.obstacles:
				var dz2: float = o["z"] - g.playerZ
				if dz2 > -20.0 and dz2 < 350.0 and not o.get("broken"):
					print("    OBST dz=%.0f kind=%s x=%.0f y=%.0f w=%.0f h=%.0f active=%s" % [dz2, str(o.get("kind")), o["x"], o["y"], o["w"], o["h"], Level.obstacle_active(o, g.time)])
		if g.stage() > start_stage:
			print("  >>> FRANCHI à t=%.1f" % g.time); break
	print("fin (stage atteint %d)" % g.stage())
	quit()
