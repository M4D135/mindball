## DÉTECTEUR RENFORCÉ de traversées : murs simples (gate_openings = source de vérité), murs MULTI,
## et OBSTACLES pleins. Multi-graines. Tolérance sur trous mobiles (test à t et t-dt) pour éviter
## les faux positifs. Chaque violation logge l'état complet (avant/après, vitesse, trous).
## Lancer : Godot --headless --path . --script res://tests/qa_tunnel2.gd -- [seed]
extends SceneTree
const Game := preload("res://core/game.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const InputState := preload("res://core/input_state.gd")
const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")

func _pass_any(ops: Array, x: float, y: float, slack: float) -> bool:
	for op in ops:
		if absf(x - float(op["x"])) <= float(op["hw"]) - C.BALL_R + slack and absf(y - float(op["y"])) <= float(op["hh"]) - C.BALL_R + slack:
			return true
	return false

func _initialize() -> void:
	var seeds := ["RICOCHEY", "DAVID", "TUNNEL", "QA4", "QA5"]
	var args := OS.get_cmdline_user_args()
	if args.size() > 0 and String(args[0]) != "--demo-mode":
		seeds = [String(args[0])]
	if "--demo-mode" in args:
		# CONFIG EXACTE de la démo sur appareil (main3d._drive_demo_input) : raquette bridée « humaine »
		DemoBot.human_speed = true
		DemoBot.avoid_obstacles = true
		DemoBot.PAD_HUMAN_SPEED = 2200.0
		print("(mode DÉMO appareil : human_speed=true @2200)")
	var total := 0
	for seed in seeds:
		var g := Game.new()
		g.set_seed(seed)
		g.enableMultiWalls = true
		g.enableEnemyPaddle = true
		g.start_game(1, 0.0)
		g.lives = 40
		var inp := InputState.new()
		var steps := 0
		var tunnels := 0
		var dims := {"HALF_W": float(C.HALF_W), "HALF_H": float(C.HALF_H)}
		while steps < 260000 and tunnels < 12:
			var pre := []
			for b in g.balls:
				pre.append({"z": b.z, "x": b.x, "y": b.y, "stuck": b.stuck})
			var t0: float = g.time
			DemoBot.demo_input(g, inp)
			g.step(C.FIXED_DT, inp)
			steps += 1
			for bi in range(mini(pre.size(), g.balls.size())):
				var b = g.balls[bi]
				if pre[bi]["stuck"] or b.stuck:
					continue
				var pz: float = pre[bi]["z"]
				# --- MURS (les deux sens de franchissement) ---
				for w in g.gates:
					if w.get("cleared") or w.get("broken") or w.get("brickWall") != null or w.get("bossWall"):
						continue
					var gz: float = w["z"]
					var fwd: bool = pz < gz - 0.5 and b.z > gz + C.BALL_R
					var back: bool = pz > gz + 0.5 and b.z < gz - C.BALL_R
					if not fwd and not back:
						continue
					var okpass := false
					if w.get("kind") == "multi":
						# multi : passe si la case n'était PAS bloquante à t0 OU t1 (tick peut basculer)
						var ok0: bool = not Level.gate_multi_blocks_ball(w, b.x, b.y, Level.tick_of(t0), C.BALL_R, dims)
						var ok1: bool = not Level.gate_multi_blocks_ball(w, b.x, b.y, Level.tick_of(g.time), C.BALL_R, dims)
						okpass = ok0 or ok1
					else:
						var ops0 := Level.gate_openings(w, t0, dims)
						var ops1 := Level.gate_openings(w, g.time, dims)
						okpass = _pass_any(ops0, b.x, b.y, 10.0) or _pass_any(ops1, b.x, b.y, 10.0) \
							or _pass_any(ops0, pre[bi]["x"], pre[bi]["y"], 10.0) or _pass_any(ops1, pre[bi]["x"], pre[bi]["y"], 10.0)
					if not okpass:
						tunnels += 1
						total += 1
						print("TUNNEL[%s] #%d stage %d %s : kind=%s gz=%.0f | z %.1f->%.1f xy(%.0f,%.0f)->(%.0f,%.0f) vz=%.0f" % [
							seed, tunnels, g.stage(), ("AV" if fwd else "AR"), str(w.get("kind")), gz, pz, b.z,
							pre[bi]["x"], pre[bi]["y"], b.x, b.y, b.vz])
						break
				# --- OBSTACLES pleins (franchir le plan DANS l'empreinte = traversée) ---
				for o in g.obstacles:
					if o.get("broken") or o.get("boss") != null:
						continue
					var oz: float = float(o["z"])
					var crossed: bool = (pz < oz - 0.5 and b.z > oz + C.BALL_R) or (pz > oz + 0.5 and b.z < oz - C.BALL_R)
					if not crossed:
						continue
					if not Level.obstacle_active(o, g.time):
						continue
					var c = Level.obstacle_center(o, g.time)
					var inside_now: bool = absf(b.x - float(c["x"])) < float(o["w"]) / 2.0 + C.BALL_R - 6.0 and absf(b.y - float(c["y"])) < float(o["h"]) / 2.0 + C.BALL_R - 6.0
					var inside_pre: bool = absf(pre[bi]["x"] - float(c["x"])) < float(o["w"]) / 2.0 + C.BALL_R - 6.0 and absf(pre[bi]["y"] - float(c["y"])) < float(o["h"]) / 2.0 + C.BALL_R - 6.0
					if inside_now and inside_pre:
						tunnels += 1
						total += 1
						print("OBST-TUNNEL[%s] #%d stage %d : oz=%.0f kind=%s | z %.1f->%.1f xy(%.0f,%.0f) vz=%.0f" % [
							seed, tunnels, g.stage(), oz, str(o.get("kind")), pz, b.z, b.x, b.y, b.vz])
						break
			if g.status == "win" or g.status == "gameover":
				break
		print("[%s] => %d traversées / %d steps (stage %d, status %s)" % [seed, tunnels, steps, g.stage(), g.status])
	print("TOTAL => %d traversées" % total)
	quit()
