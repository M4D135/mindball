## qa_tundetect.gd — DÉTECTEUR ROBUSTE de TUNNEL (la balle traverse un obstacle SOLIDE sans rebondir).
##
## Principe : pour CHAQUE balle non-stuck et CHAQUE step, on mémorise (prevZ_avant, vz_avant) AVANT le
## step et on compare à (z_apres, vz_apres) APRÈS le step. Si le segment [prevZ_avant -> z_apres] FRANCHIT
## le plan d'un obstacle SOLIDE actif, DANS son emprise (centre via Level.obstacle_center / paddle.x si
## track), et que vz N'A PAS changé de signe -> la balle a "tunnelé" l'obstacle (elle aurait dû rebondir).
## Exclusions : obstacle broken, inactif, bumper (renvoi normal), et pierceT>0 (perçage légitime).
extends SceneTree

const Game := preload("res://core/game.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const InputState := preload("res://core/input_state.gd")
const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")

const MAX_STEPS := 220000

func _initialize() -> void:
	var g := Game.new()
	g.set_seed("RICOCHEY")
	g.enableMultiWalls = true
	g.enableEnemyPaddle = true
	g.start_game(1, 0.0)
	g.lives = 200

	var inp := InputState.new()
	var steps := 0
	var total_tunnels := 0
	var per_stage := {}        # stage -> count
	var logged := 0
	var first_events := []     # <= 15 premiers events détaillés

	while steps < MAX_STEPS:
		DemoBot.demo_input(g, inp)

		# --- snapshot AVANT le step : par balle non-stuck, (prevZ effectif, vz) ---
		# prevZ_avant = la position z RÉELLE de la balle avant ce step (= b.z courant).
		var pre := []   # array de dict {ball, z0, vz0, x0, y0}
		for b in g.balls:
			if b.stuck:
				continue
			pre.append({"ball": b, "z0": b.z, "vz0": b.vz, "x0": b.x, "y0": b.y})

		# ALIGNEMENT SUBSTEP : step(FIXED_DT) lance N substeps (N∈{0,1,2}) selon l'accumulateur interne
		# _acc (jitter flottant) → si la fenêtre [avant/après] couvre 0 ou 2 substeps, l'écart pré/post peut
		# franchir un plan « sans rebond apparent » = ALIASING (faux positif). On compte les substeps via
		# g.time (chaque substep ajoute FIXED_DT) et on n'analyse QUE les steps à 1 substep → la fenêtre =
		# pile la granularité de collision du moteur. (On NE force PAS _acc : trajectoire = jeu réel.)
		var t_before := g.time
		g.step(C.FIXED_DT, inp)
		steps += 1
		var n_sub := int(round((g.time - t_before) / C.FIXED_DT))
		if n_sub != 1:
			if g.status == "win" or g.status == "gameover":
				break
			continue

		var pierce_active := g.pierceT > 0.0

		# --- après le step : pour chaque balle suivie, teste le franchissement de chaque obstacle solide ---
		for rec in pre:
			var b = rec["ball"]
			if b.stuck:
				continue
			# La balle peut avoir été retirée des survivors (perte de vie). On ne la teste alors pas
			# (elle n'est plus dans g.balls), mais comme on garde la référence l'objet existe encore ;
			# on vérifie qu'elle est toujours active dans la sim.
			if not (b in g.balls):
				continue
			var z0: float = rec["z0"]
			var z1: float = b.z
			var vz0: float = rec["vz0"]
			var vz1: float = b.vz

			for o in g.obstacles:
				if o.get("broken"):
					continue
				if o.get("kind") == "bumper":
					continue   # bumper = renvoi radial normal, pas un mur solide
				if not Level.obstacle_active(o, g.time):
					continue
				var oz: float = float(o["z"])
				# le segment [z0 -> z1] franchit-il le plan oz ?
				var crossed := (z0 < oz and z1 >= oz) or (z0 > oz and z1 <= oz)
				if not crossed:
					continue
				# ROBUSTESSE — anti-faux-positif : un VRAI tunnel = la balle a traversé en VOL LIBRE.
				# Si le moteur a REPOSITIONNÉ la balle (rebond sur ce plan OU un autre : b.z = oz±1, cap,
				# gate, far-wall), z1 ne correspond PAS à z0 + vz0*dt → ce n'est pas un tunnel franc mais une
				# balle repositionnée dont la position xy FINALE tombe par hasard dans une emprise mobile.
				# On exige donc un déplacement z LIBRE (pas de snap) pour confirmer la traversée.
				var z_free: float = z0 + vz0 * C.FIXED_DT
				if absf(z1 - z_free) > C.BALL_R:
					continue
				# centre de l'emprise au temps courant
				var cx: float
				var cy: float
				if o.get("track"):
					cx = g.paddle.x
					cy = float(o["y"])
				else:
					var ctr := Level.obstacle_center(o, g.time)
					cx = float(ctr["x"])
					cy = float(ctr["y"])
				var hw: float = float(o["w"]) / 2.0 + C.BALL_R
				var hh: float = float(o["h"]) / 2.0 + C.BALL_R
				# DANS l'emprise (xy) ? — test à la position FINALE ET à la position de DÉPART (la balle a
				# pu se déplacer en xy pendant le step ; on exige qu'elle soit dans l'emprise au franchissement).
				var bx0: float = rec["x0"]
				var by0: float = rec["y0"]
				var in_final := absf(b.x - cx) <= hw and absf(b.y - cy) <= hh
				var in_start := absf(bx0 - cx) <= hw and absf(by0 - cy) <= hh
				if not (in_final and in_start):
					continue
				# perçage légitime ?
				if pierce_active and o.get("boss") == null:
					continue
				# vz a-t-il changé de signe ? (rebond) -> alors PAS un tunnel
				# signe : >0 (vers le fond) vs <0 (vers le joueur). 0 traité comme "pas de rebond net".
				var changed_sign := (vz0 > 0.0 and vz1 < 0.0) or (vz0 < 0.0 and vz1 > 0.0)
				if changed_sign:
					continue
				# => TUNNEL confirmé : franchi le plan dans l'emprise, solide, actif, pas de rebond.
				total_tunnels += 1
				var st := g.stage()
				per_stage[st] = int(per_stage.get(st, 0)) + 1
				# ROOT CAUSE : un gate "mur plein" juste DERRIÈRE l'obstacle (à < travel d'un substep) renvoie
				# la balle en arrière (vz<0) → l'obstacle la voit "revenir" et la repousse de l'AUTRE côté
				# (branche else : b.z=oz+1, vz=+) = double-rebond gate↔obstacle qui éjecte la balle au-delà.
				var travel: float = absf(vz0) * C.FIXED_DT + C.BALL_R
				var near_gate_z := INF
				var near_gate_gap := INF
				for gw in g.gates:
					if gw.get("bossWall"):
						continue
					var gz: float = float(gw["z"])
					if gz <= oz or gz - oz > travel:
						continue   # on cherche un mur JUSTE derrière (côté loin) de l'obstacle
					if gz - oz < near_gate_gap:
						near_gate_gap = gz - oz
						near_gate_z = gz
				if logged < 15:
					logged += 1
					var ev := {
						"n": logged, "step": steps, "stage": st,
						"kind": str(o.get("kind")),
						"boss": o.get("boss"),
						"electric": o.get("electric"),
						"track": o.get("track"),
						"active": Level.obstacle_active(o, g.time),
						"oz": snappedf(oz, 0.1),
						"z0": snappedf(z0, 0.1), "z1": snappedf(z1, 0.1),
						"bx": snappedf(b.x, 0.1), "by": snappedf(b.y, 0.1),
						"cx": snappedf(cx, 0.1), "cy": snappedf(cy, 0.1),
						"w": snappedf(float(o["w"]), 0.1), "h": snappedf(float(o["h"]), 0.1),
						"vz0": snappedf(vz0, 0.1), "vz1": snappedf(vz1, 0.1),
						"pierceT": snappedf(g.pierceT, 0.001),
						"playerZ": snappedf(g.playerZ, 0.1),
						"nearGateZ": (snappedf(near_gate_z, 0.1) if near_gate_z != INF else null),
						"nearGateGap": (snappedf(near_gate_gap, 0.1) if near_gate_gap != INF else null),
					}
					first_events.append(ev)
					print("TUNNEL #%d step=%d stage=%d kind=%s boss=%s elec=%s track=%s active=%s oz=%.0f z0=%.0f z1=%.0f b=(%.0f,%.0f) c=(%.0f,%.0f) wh=(%.0f,%.0f) vz0=%.0f vz1=%.0f pierceT=%.2f nearGateZ=%s gap=%s" % [
						logged, steps, st, str(o.get("kind")), str(o.get("boss")), str(o.get("electric")), str(o.get("track")),
						str(Level.obstacle_active(o, g.time)), oz, z0, z1, b.x, b.y, cx, cy, float(o["w"]), float(o["h"]), vz0, vz1, g.pierceT,
						(("%.0f" % near_gate_z) if near_gate_z != INF else "none"), (("%.0f" % near_gate_gap) if near_gate_gap != INF else "none")])

		if g.status == "win" or g.status == "gameover":
			break

	# --- résumé parseable ---
	var stage_reached := g.stage()
	print("=== TUNDETECT SUMMARY ===")
	print("RESULT total_tunnels=%d steps=%d stage_reached=%d status=%s" % [total_tunnels, steps, stage_reached, g.status])
	var keys := per_stage.keys()
	keys.sort()
	for k in keys:
		print("PERSTAGE stage=%d tunnels=%d" % [k, int(per_stage[k])])
	print("=== END SUMMARY ===")
	# JSON compact pour parsing robuste
	print("JSON " + JSON.stringify({
		"total_tunnels": total_tunnels,
		"steps": steps,
		"stage_reached": stage_reached,
		"status": g.status,
		"per_stage": per_stage,
		"first_events": first_events,
	}))
	quit()
