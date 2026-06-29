## DemoBot.gd — port de src/core/demoBot.ts. IA partagée (démo attract + harnais de test).
## La raquette se TÉLÉPORTE à sa cible → prédire le point de chute = attraper à coup sûr.
class_name DemoBot
extends RefCounted

const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")

## Mode TEST RÉALISTE : la raquette ne se téléporte plus, elle bouge à vitesse HUMAINE finie → le bot
## rate parfois les balles rapides et PERD (au lieu d'attraper à coup sûr). Pour tester l'équité du jeu.
static var human_speed := false
static var avoid_obstacles := true   # vise la MARGE LIBRE du trou (évite les obstacles non-cassables = anti-triche)
static var PAD_HUMAN_SPEED := 2600.0   # unités/s (configurable pour les tests ; vrai jeu = raquette suit le doigt, sans limite)

## Vitesse latérale pour que la balle (repliée sur ±lim par les parois) atterrisse à `tgt` au mur.
## On essaie tous les pré-images de `tgt` sous le repli triangulaire (période 4·lim) et on garde
## celui qui demande le PLUS PETIT offset (donc le rattrapage le plus sûr) tout en restant ≤ vitesse max.
static func _aim_v(land: float, tgt: float, dist: float, vz: float, lim: float) -> float:
	var period := 4.0 * lim
	var best_v := INF
	var best_off := INF
	for n in range(-2, 3):
		for cand in [tgt + period * n, 2.0 * lim - tgt + period * n]:
			var need: float = (cand - land) * vz / dist
			if absf(need) <= C.MAX_SIDE_V and absf(need) < best_off:
				best_off = absf(need)
				best_v = need
	if best_v == INF:
		best_v = clampf((tgt - land) * vz / dist, -C.MAX_SIDE_V, C.MAX_SIDE_V)
	return best_v

## SIMULATION du point de chute de la balle au plan raquette `pZ`, avec la MÊME physique que
## Ball.integrate (effet/spin qui courbe vx/vy + rebonds parois). Bien plus précis que le repli
## triangulaire (qui ignore le spin) → le bot rattrape les balles rapides et à effet sans les rater.
static func _sim_landing(b, pZ: float, hw: float, hh: float) -> Dictionary:
	var x: float = b.x
	var y: float = b.y
	var z: float = b.z
	var vx: float = b.vx
	var vy: float = b.vy
	var vz: float = b.vz
	var sp: float = b.spin
	var spy: float = b.spin_y
	if vz >= 0.0:
		return {"x": x, "y": y}   # balle qui s'éloigne : rien à rattraper pour l'instant
	var dt: float = C.FIXED_DT
	var lim_x: float = hw - C.BALL_R
	var lim_y: float = hh - C.BALL_R
	var guard := 0
	while z > pZ and guard < 6000:
		guard += 1
		if sp != 0.0 or spy != 0.0:
			vx = clampf(vx + sp * dt, -C.MAX_SIDE_V, C.MAX_SIDE_V)
			vy = clampf(vy + spy * dt, -C.MAX_SIDE_V, C.MAX_SIDE_V)
			sp *= C.SPIN_DECAY
			spy *= C.SPIN_DECAY
		x += vx * dt
		y += vy * dt
		z += vz * dt
		if x < -lim_x:
			x = -lim_x; vx = absf(vx)
		elif x > lim_x:
			x = lim_x; vx = -absf(vx)
		if y < -lim_y:
			y = -lim_y; vy = absf(vy)
		elif y > lim_y:
			y = lim_y; vy = -absf(vy)
	return {"x": x, "y": y}

## Replie une position dans [-bound, bound] par réflexions (onde triangulaire).
static func _fold(p: float, bound: float) -> float:
	var span := 4.0 * bound
	var m := fmod(fmod(p + bound, span) + span, span)
	if m > 2.0 * bound:
		m = span - m
	return m - bound

## Prochain MUR non franchi devant le joueur, dans ]pZ, beforeZ[.
static func _next_gate(g, pZ: float, beforeZ: float):
	var best = null
	var bz := INF
	for w in g.gates:
		if w.get("cleared") or w.get("bossWall") or w["z"] <= pZ or w["z"] >= beforeZ:
			continue
		var threaded := false
		for b in g.balls:
			if not b.stuck and b.z >= w["z"]:
				threaded = true
				break
		if not threaded and w["z"] < bz:
			bz = w["z"]
			best = w
	return best

## MUR MULTI-CARTES : cellule OUVERTE a l'arrivee a viser. Prefere une cellule qui reste ouverte
## longtemps (= sur un chemin actif, pas un clignotement bref) ET proche de la balle (peu de deplacement).
## Retourne {x,y} du centre de cellule, ou null si aucune (rare) -> le bot vise le centre.
static func _multi_target(wall, tick: int, ballX: float, ballY: float, HW: float, HH: float):
	var cols: int = wall["gridCols"]
	var rows: int = wall["gridRows"]
	var cellW: float = 2.0 * HW / cols
	var cellH: float = 2.0 * HH / rows
	var best = null
	var bestScore := -INF
	for cc in range(cols):
		for rr in range(rows):
			if not Level.gate_cell_open(wall, cc, rr, tick - 2):
				continue
			if not Level.gate_cell_open(wall, cc, rr, tick):
				continue
			var openLen := 0
			for dt in range(0, 36):
				if Level.gate_cell_open(wall, cc, rr, tick + dt):
					openLen += 1
				else:
					break
			var cx: float = -HW + (cc + 0.5) * cellW
			var cy: float = -HH + (rr + 0.5) * cellH
			var prox: float = 1.0 - (absf(cx - ballX) + absf(cy - ballY)) / (2.0 * (HW + HH))
			var score: float = float(openLen) + prox
			if score > bestScore:
				bestScore = score
				best = {"x": cx, "y": cy}
	return best

## ANTI-OBSTACLE : retranche du rectangle du trou l'empreinte (élargie de BALL_R, identique à l'anti-triche
## game.gd) des obstacles NON cassables au plan du trou, et renvoie le centre de la plus grande MARGE LIBRE.
## Briques ignorées (la balle les casse). Si tout est bouché → centre original (la balle tape, filet 9s).
static func _free_margin_target(g, wall, gpf, landX: float, landY: float, arrival: float) -> Dictionary:
	var loX: float = float(gpf["x"]) - float(gpf["hw"])
	var hiX: float = float(gpf["x"]) + float(gpf["hw"])
	var loY: float = float(gpf["y"]) - float(gpf["hh"])
	var hiY: float = float(gpf["y"]) + float(gpf["hh"])
	var pz: float = g.playerZ
	var span: float = float(wall["z"]) - pz
	if span < 1.0:
		return {"x": float(gpf["x"]), "y": float(gpf["y"])}
	var minW: float = 2.0 * C.BALL_R + 8.0
	for o in g.obstacles:
		if o.get("broken") or o.get("boss") != null or o.get("kind") == "brick" or o.get("track"):
			continue
		var oz: float = float(o["z"])
		if oz <= pz or oz >= float(wall["z"]):
			continue
		if not Level.obstacle_active(o, g.time + arrival):
			continue
		var t: float = (oz - pz) / span
		if t < 0.06:
			continue
		var oc := Level.obstacle_center(o, g.time + arrival)
		var ox: float = landX + (float(oc["x"]) - landX) / t
		var oy: float = landY + (float(oc["y"]) - landY) / t
		var fhw: float = (float(o["w"]) / 2.0 + C.BALL_R) / t
		var fhh: float = (float(o["h"]) / 2.0 + C.BALL_R) / t
		if ox - fhw >= hiX or ox + fhw <= loX or oy - fhh >= hiY or oy + fhh <= loY:
			continue
		var rightW: float = hiX - (ox + fhw)
		var leftW: float = (ox - fhw) - loX
		var topH: float = (oy - fhh) - loY
		var botH: float = hiY - (oy + fhh)
		var bw: float = minW
		var sel: int = -1
		if rightW >= bw:
			bw = rightW; sel = 0
		if leftW >= bw:
			bw = leftW; sel = 1
		if topH >= bw:
			bw = topH; sel = 2
		if botH >= bw:
			bw = botH; sel = 3
		if sel == 0:
			loX = ox + fhw
		elif sel == 1:
			hiX = ox - fhw
		elif sel == 2:
			hiY = oy - fhh
		elif sel == 3:
			loY = oy + fhh
	if hiX - loX >= 2.0 * C.BALL_R and hiY - loY >= 2.0 * C.BALL_R:
		return {"x": (loX + hiX) * 0.5, "y": (loY + hiY) * 0.5}
	return {"x": float(gpf["x"]), "y": float(gpf["y"])}

## Remplit `inp` avec le coup de l'IA pour l'état courant de `g` (un Game).
static func demo_input(g, inp):
	# Le bot joue « honnête » : PAS d'aide à la visée (sinon elle parasiterait sa propre visée calculée
	# dans cette fonction, et les garde-fous/goldens deviendraient instables). Le joueur humain la garde.
	g.aimAssistEnabled = false
	var pZ: float = g.playerZ
	var ball = g.balls[0] if g.balls.size() > 0 else null
	var best := INF
	for b in g.balls:
		if b.stuck:
			continue
		var d = b.z - pZ
		if d >= -2.0 * C.BALL_R and d < best:
			best = d
			ball = b

	inp.launch = g.status == "ready" or g.status == "intro"
	inp.restart = false
	inp.menuStart = 0
	inp.pauseToggle = false
	inp.quit = false
	inp.muteToggle = false
	inp.advance = true

	var limX: float = g.world.paddle_lim_x()
	var limY: float = g.world.paddle_lim_y()
	var throttle := 0.5
	if ball != null:
		var landX: float = ball.x
		var landY: float = ball.y
		if ball.vz < -1:
			var land := _sim_landing(ball, pZ, g.world.HALF_W, g.world.HALF_H)
			landX = land["x"]
			landY = land["y"]
		var boss = null
		for o in g.obstacles:
			if o.get("boss") != null and not o.get("broken") and o["z"] > pZ:
				boss = o
				break
		var wall = _next_gate(g, pZ, boss["z"] if boss != null else INF)
		var aimingBoss := wall == null and boss != null
		var tgtX = null
		var tgtY = null
		if wall != null:
			var gp := Level.gate_gap(wall, g.time)
			tgtX = gp["x"]
			tgtY = gp["y"]
		elif boss != null:
			tgtX = boss["x"]
			tgtY = boss["y"]
		var edgeX: float = g.world.paddle_lim_x() * 0.68
		var edgeY: float = g.world.paddle_lim_y() * 0.68
		var padX := landX
		var padY := landY
		if tgtX != null and tgtY != null:
			# TOUJOURS VISER LE TROU (même quand la balle revient près d'un bord — la visée fold-aware
			# gère les rebonds). Avant, près du bord, le bot repoussait juste au centre sans jamais
			# enfiler un trou décentré → coincé. C'était LA cause des morts "coincé mur".
			var aim_z: float = wall["z"] if wall != null else (boss["z"] if boss != null else pZ + 1500.0)
			var dist_w: float = maxf(150.0, aim_z - pZ)
			var vz_post: float = minf(C.MAX_VZ, maxf(C.INITIAL_VZ, absf(ball.vz)))
			# ANTICIPATION du trou MOBILE : la balle met `arrival` s à atteindre le mur ; on vise où le
			# trou SERA à cet instant (pas où il est). Indispensable avec les balles rapides.
			var arrival: float = dist_w / vz_post
			if wall != null:
				var gpf := Level.gate_gap(wall, g.time + arrival)
				tgtX = gpf["x"]
				tgtY = gpf["y"]
				# DOUBLE-MUR : plusieurs gates au MÊME plan (ex. edge + hole superposés au stage 49). On vise
				# l'INTERSECTION de leurs trous — viser le centre d'un seul raterait l'autre gate -> blocage.
				var loX: float = gpf["x"] - gpf["hw"]; var hiX: float = gpf["x"] + gpf["hw"]
				var loY: float = gpf["y"] - gpf["hh"]; var hiY: float = gpf["y"] + gpf["hh"]
				for w2 in g.gates:
					if w2 == wall or w2.get("cleared") or w2.get("bossWall") or w2.get("brickWall") != null:
						continue
					if absf(w2["z"] - wall["z"]) > 40.0:
						continue
					var g2 := Level.gate_gap(w2, g.time + arrival)
					loX = maxf(loX, g2["x"] - g2["hw"]); hiX = minf(hiX, g2["x"] + g2["hw"])
					loY = maxf(loY, g2["y"] - g2["hh"]); hiY = minf(hiY, g2["y"] + g2["hh"])
				if hiX - loX >= 2.0 * C.BALL_R and hiY - loY >= 2.0 * C.BALL_R:
					tgtX = (loX + hiX) * 0.5
					tgtY = (loY + hiY) * 0.5
				# MUR MULTI-CARTES : viser une CELLULE OUVERTE (le placeholder 2x2 ci-dessus n'aide pas)
				if wall.get("kind") == "multi":
					var mt = _multi_target(wall, Level.tick_of(g.time + arrival), landX, landY, g.world.HALF_W, g.world.HALF_H)
					if mt != null:
						tgtX = mt["x"]
						tgtY = mt["y"]
				# ANTI-OBSTACLE (anti-triche) : viser la MARGE LIBRE du trou si un obstacle non-cassable la masque
				if avoid_obstacles and wall.get("kind") != "multi":
					var ft = _free_margin_target(g, wall, gpf, landX, landY, arrival)
					tgtX = ft["x"]
					tgtY = ft["y"]
			# visée tenant compte des REBONDS sur parois (pré-image la plus proche → offset minimal).
			var wantVx: float = _aim_v(landX, tgtX, dist_w, vz_post, g.world.paddle_lim_x())
			var wantVy: float = _aim_v(landY, tgtY, dist_w, vz_post, g.world.paddle_lim_y())
			padX = landX - wantVx / C.PAD_SIDE_MULT
			padY = landY - wantVy / C.PAD_SIDE_MULT
		else:
			# Pas de mur/boss devant : on garde la balle vivante en l'éloignant des bords.
			if abs(landX) > edgeX:
				padX = landX - signf(landX) * 75.0
			if abs(landY) > edgeY:
				padY = landY - signf(landY) * 75.0
		# RAMASSAGE DES BONUS (jeu humain : on prend les vies !). Fenêtre SÛRE = la balle vient d'être
		# renvoyée (vz>=0) ou est loin → la raquette est libre, on la place sur un bonus utile juste
		# devant pour le gober en passant. Priorité absolue à "life".
		var grabbing := false
		if ball.vz >= 0.0 or (ball.z - pZ) > 900.0:
			var best_p = null
			var best_pz: float = INF
			var best_rank: int = 99
			for p in g.powerups:
				if p.get("taken"):
					continue
				var pz: float = p["z"]
				if pz <= pZ + 24.0 or pz > pZ + 620.0:
					continue
				var rank: int = ["life", "bigger", "shield", "glue", "x2", "slow", "multi", "pierce"].find(String(p["kind"]))
				if rank < 0:
					continue
				# vie d'abord, sinon le plus proche
				if rank < best_rank or (rank == best_rank and pz < best_pz):
					best_rank = rank
					best_pz = pz
					best_p = p
			if best_p != null:
				padX = best_p["x"]
				padY = best_p["y"]
				grabbing = true
		# FILET DE SÉCURITÉ catch (sauf si on ramasse un bonus en fenêtre sûre) : on garde la visée
		# MAIS on borne l'écart raquette↔point de chute à la COUVERTURE réelle de la raquette → le
		# rattrapage reste garanti tout en visant. Comme un bon joueur qui ne lâche jamais la balle.
		if not grabbing:
			# Clamp relâché (0.66) : la prédiction spin est précise → on peut viser plus loin pour atteindre
			# les trous décentrés sans rater le rattrapage.
			var cvx: float = maxf(12.0, (g.paddle.eff_hw() - C.BALL_R) * 0.66)
			var cvy: float = maxf(12.0, (g.paddle.eff_hh() - C.BALL_R) * 0.66)
			padX = landX + clampf(padX - landX, -cvx, cvx)
			padY = landY + clampf(padY - landY, -cvy, cvy)
			# ANTI-PIN au bord : si la balle est collée à un bord (|land| ~ lim) et le trou est loin de
			# l'AUTRE côté, on ne peut pas la pousser au-delà du bord. On met la raquette du côté bord pour
			# la renvoyer DANS le mur → elle rebondit vers le centre/trou (sinon vy/vx reste ~0 → pinnée).
			if tgtY != null:
				if landY > limY * 0.9 and float(tgtY) < landY - 120.0:
					padY = minf(landY - 70.0, limY)
				elif landY < -limY * 0.9 and float(tgtY) > landY + 120.0:
					padY = maxf(landY + 70.0, -limY)
			if tgtX != null:
				if landX > limX * 0.9 and float(tgtX) < landX - 120.0:
					padX = minf(landX - 70.0, limX)
				elif landX < -limX * 0.9 and float(tgtX) > landX + 120.0:
					padX = maxf(landX + 70.0, -limX)
		var tgtPX: float = clampf(padX, -limX, limX)
		var tgtPY: float = clampf(padY, -limY, limY)
		if human_speed:
			# vitesse HUMAINE : la raquette ne se téléporte pas, elle se rapproche de la cible à PAD_HUMAN_SPEED.
			var st: float = PAD_HUMAN_SPEED * C.FIXED_DT
			tgtPX = move_toward(g.paddle.x, tgtPX, st)
			tgtPY = move_toward(g.paddle.y, tgtPY, st)
		inp.paddleX = clampf(tgtPX / limX, -1.0, 1.0)
		inp.paddleY = clampf(tgtPY / limY, -1.0, 1.0)
		var ahead = ball.z - pZ
		throttle = 1.5 if ahead > 600 else (1.0 if ahead > 150 else 0.6)
		# Approche d'un mur NON franchi : RALENTIR (sans s'arrêter → catchs fiables, allers-retours courts)
		# pour multiplier les volées d'alignement AVANT d'être collé au mur (où la balle ne peut plus
		# atteindre un trou décentré). C'est la diff. avec l'arrêt total qui cassait les rattrapages.
		if wall != null:
			var wd: float = wall["z"] - pZ
			if wd < 800.0:
				throttle = minf(throttle, 0.3)
	inp.throttle = throttle
	inp.advanceFast = throttle > 1.2
	return inp
