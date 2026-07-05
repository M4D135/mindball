## TRICHE JOUEUR (affiné) : le couloir dépasse-t-il un obstacle non cassé avec une balle BLOQUÉE dessus (face proche) ?
extends SceneTree
const Game := preload("res://core/game.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const InputState := preload("res://core/input_state.gd")
const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")
func _initialize() -> void:
	if "--demo-mode" in OS.get_cmdline_user_args():
		DemoBot.human_speed = true
		DemoBot.avoid_obstacles = true
		DemoBot.PAD_HUMAN_SPEED = 2200.0
		print("(mode DÉMO appareil : human_speed=true @2200)")
	var g := Game.new(); g.set_seed("RICOCHEY"); g.enableMultiWalls=true; g.enableEnemyPaddle=true
	g.start_game(1, 0.0); g.lives = 60
	var inp := InputState.new(); var steps := 0; var cheats := 0
	var prevPZ := 0.0
	while steps < 500000 and cheats < 25:
		DemoBot.demo_input(g, inp); var thr := inp.throttle
		prevPZ = g.playerZ
		g.step(C.FIXED_DT, inp); steps += 1
		for w in g.gates:
			if w.get("bossWall") or w.get("brickWall") != null or w.get("broken"): continue
			var gzw: float = float(w["z"])
			# MUR CLEARED : le couloir ne doit pas franchir son PLAN avec une balle encore CÔTÉ JOUEUR
			# (sinon elle est TRAÎNÉE à travers le plein = « il traverse les murs de force »).
			if w.get("cleared"):
				if prevPZ < gzw and g.playerZ >= gzw:
					for b in g.balls:
						if not b.stuck and b.z < gzw - C.BALL_R:
							cheats += 1
							print("CHEAT CLEARED-DRAG #%d stage %d : couloir franchit gz=%.0f avec balle côté joueur (b.z=%.0f)" % [cheats, g.stage(), gzw, b.z])
							break
				continue
			if g.playerZ >= gzw:
				cheats += 1; print("CHEAT GATE #%d stage %d z=%.0f>=%.0f" % [cheats,g.stage(),g.playerZ,gzw]); w["cleared"]=true; break
		for o in g.obstacles:
			if o.get("broken") or o.get("boss") != null or o.get("electric"): continue
			if g.playerZ <= o["z"]: continue
			if not Level.obstacle_active(o, g.time): continue
			var oc = {"x": g.paddle.x, "y": o["y"]} if o.get("track") else Level.obstacle_center(o, g.time)
			for b in g.balls:
				if b.stuck: continue
				if b.z <= o["z"] + C.BALL_R and absf(b.x - float(oc["x"])) < float(o["w"])/2.0 + C.BALL_R and absf(b.y - float(oc["y"])) < float(o["h"])/2.0 + C.BALL_R:
					cheats += 1
					print("CHEAT OBST #%d stage %d : playerZ=%.0f > obst z=%.0f kind=%s, balle BLOQUÉE (z=%.0f) thr=%.1f" % [cheats,g.stage(),g.playerZ,o["z"],str(o.get("kind")),b.z,thr])
					o["broken"]=true; break
		if g.status == "win" or g.status == "gameover": break
	print("=> %d triches en %d steps (stage %d)" % [cheats, steps, g.stage()])
	quit()
