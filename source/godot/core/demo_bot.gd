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
static func _sim_landing(g, b, pZ: float, hw: float, hh: float) -> Dictionary:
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
		# AIMANTS : la vraie sim dévie la balle (_apply_magnets) — le bot prédit AVEC, sinon il rate
		# systématiquement les rattrapages sur les niveaux à aimants (même formule, point ou paroi).
		if g.magnets.size() > 0:
			for m in g.magnets:
				var mdz: float = absf(z - float(m["z"]))
				if mdz > float(m["zr"]):
					continue
				var mk: float = (1.0 - mdz / float(m["zr"])) * float(m["strength"]) * dt
				if m.has("x"):
					var ddx: float = float(m["x"]) - x
					var ddy: float = float(m["y"]) - y
					var dl: float = sqrt(ddx * ddx + ddy * ddy)
					if dl > 1.0:
						vx += mk * ddx / dl
						vy += mk * ddy / dl
				elif int(m["side"]) == 0:
					vx -= mk
				elif int(m["side"]) == 1:
					vx += mk
				elif int(m["side"]) == 2:
					vy -= mk
				else:
					vy += mk
			vx = clampf(vx, -C.MAX_SIDE_V, C.MAX_SIDE_V)
			vy = clampf(vy, -C.MAX_SIDE_V, C.MAX_SIDE_V)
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
		# les murs CLEARED restent des CIBLES tant que la balle est de CE côté (elle doit re-passer
		# par le trou — plus d'écrasement contre le plein, le bot re-vise au lieu de pousser).
		if w.get("bossWall") or w["z"] <= pZ or w["z"] >= beforeZ:
			continue
		var threaded := false
		for b in g.balls:
			if not b.stuck and b.z >= w["z"] + maxf(0.0, float(w.get("thick", 0.0))):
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

## ANTI-TRICHE (bot HONNÊTE) : si un obstacle SOLIDE indestructible est sur la trajectoire rectiligne
## balle→cible, on décale la cible pour que la balle le CONTOURNE. On ne pousse JAMAIS la balle dans un
## solide (c'était la cause du « pousse jusqu'à traverser »). Les cassables/bumpers restent des cibles OK.
static func _dodge_obstacles(g, landX: float, landY: float, tgtX: float, tgtY: float, aimZ: float, pZ: float, arrival: float) -> Dictionary:
	var span: float = maxf(1.0, aimZ - pZ)
	var best = null
	var best_z: float = INF
	for o in g.obstacles:
		# on n'ÉVITE que le SOLIDE indestructible : les cassables (hp != null : briques, cubes cassables),
		# bumpers et boss sont des cibles/renvois LÉGITIMES (le bot doit pouvoir les frapper).
		if o.get("broken") or o.get("hp") != null or o.get("cassable") or o.get("boss") != null:
			continue
		if o.get("kind") == "bumper":
			continue
		var oz: float = float(o["z"])
		if oz <= pZ + C.BALL_R or oz >= aimZ - C.BALL_R:
			continue
		if not Level.obstacle_active(o, g.time + arrival * ((oz - pZ) / span)):
			continue
		var f: float = (oz - pZ) / span
		var oc := Level.obstacle_center(o, g.time + arrival * f)
		var px: float = lerpf(landX, tgtX, f)
		var py: float = lerpf(landY, tgtY, f)
		var hw: float = float(o["w"]) * 0.5 + C.BALL_R + 6.0   # = empreinte de COLLISION réelle (BALL_R + COLLISION_SLOP=4) + marge
		var hh: float = float(o["h"]) * 0.5 + C.BALL_R + 6.0
		if absf(px - float(oc["x"])) < hw and absf(py - float(oc["y"])) < hh and oz < best_z:
			best_z = oz
			best = {"ocx": float(oc["x"]), "ocy": float(oc["y"]), "hw": hw, "hh": hh, "f": f, "px": px, "py": py}
	if best == null:
		return {"x": tgtX, "y": tgtY}
	var f2: float = best["f"]
	# obstacle TROP PRÈS du joueur (f2 petit) : /f2 amplifierait la visée jusqu'au bord du trou (marge nulle).
	# On ne dodge pas ces cas (invisable de toute façon) → la balle rebondit honnêtement dessus si besoin.
	if f2 < 0.28:
		return {"x": tgtX, "y": tgtY}
	# sortir l'interception de l'empreinte par le côté le PLUS PROCHE, reporté sur la cible via /f
	var dxl: float = (best["ocx"] - best["hw"]) - best["px"]
	var dxr: float = (best["ocx"] + best["hw"]) - best["px"]
	var shift_x: float = dxr if absf(dxr) < absf(dxl) else dxl
	var dyt: float = (best["ocy"] - best["hh"]) - best["py"]
	var dyb: float = (best["ocy"] + best["hh"]) - best["py"]
	var shift_y: float = dyb if absf(dyb) < absf(dyt) else dyt
	if absf(shift_x) <= absf(shift_y):
		return {"x": tgtX + shift_x / f2, "y": tgtY}
	return {"x": tgtX, "y": tgtY + shift_y / f2}

## MEILLEURE OUVERTURE d'un mur à trous (éditeur) au moment où la balle ARRIVERA : admissible
## (formes, rotation, portes cycliques — via opening_admits, la MÊME vérité que la collision),
## large, et proche du point de chute. Porte fermée à l'arrivée → on vise le créneau suivant
## (la balle fera une volée de plus, le bot n'insiste pas contre du plein).
static func _best_opening(wall, t_arr: float, ballX: float, ballY: float, dims: Dictionary):
	var best = null
	for dtk in [0.0, 0.45, 0.9, 1.5]:
		var bestScore := -INF
		for op in Level.gate_openings(wall, t_arr + dtk, dims):
			var pc: Vector2 = Level.opening_pass_center(op)
			if not Level.opening_admits(op, pc.x, pc.y, C.BALL_R + 2.0):
				continue
			var margin: float = minf(float(op["hw"]), float(op["hh"]))
			var score: float = margin * 0.01 - (absf(pc.x - ballX) + absf(pc.y - ballY)) * 0.002
			if score > bestScore:
				bestScore = score
				best = {"x": pc.x, "y": pc.y, "hw": float(op["hw"]), "hh": float(op["hh"])}
		if best != null:
			break   # un créneau plus TÔT vaut toujours mieux qu'un plus tard
	return best

## Remplit `inp` avec le coup de l'IA pour l'état courant de `g` (un Game).
static func demo_input(g, inp):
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

	var ballLimX: float = g.world.paddle_lim_x()
	var ballLimY: float = g.world.paddle_lim_y()
	var limX: float = maxf(1.0, g.world.HALF_W - g.paddle.eff_hw())
	var limY: float = maxf(1.0, g.world.HALF_H - g.paddle.eff_hh())
	var throttle := 0.5
	if String(g.status) == "ready" and ball != null and ball.stuck:
		var wall0 = _next_gate(g, pZ, INF)
		var startX := 0.0
		var startY := 0.0
		if wall0 != null:
			var bo0 = _best_opening(wall0, g.time, ball.x, ball.y, {"HALF_W": g.world.HALF_W, "HALF_H": g.world.HALF_H})
			if bo0 != null:
				startX = float(bo0["x"])
				startY = float(bo0["y"])
			else:
				var gp0 := Level.gate_gap(wall0, g.time)
				startX = float(gp0["x"])
				startY = float(gp0["y"])
		var launchX := clampf(startX, -limX, limX)
		var launchY := clampf(startY, -limY, limY)
		if human_speed:
			var st0: float = PAD_HUMAN_SPEED * C.FIXED_DT
			launchX = move_toward(g.paddle.x, launchX, st0)
			launchY = move_toward(g.paddle.y, launchY, st0)
		inp.paddleX = clampf(launchX / limX, -1.0, 1.0)
		inp.paddleY = clampf(launchY / limY, -1.0, 1.0)
		inp.throttle = 0.35
		inp.advanceFast = false
		inp.launch = absf(g.paddle.x - startX) <= 28.0 and absf(g.paddle.y - startY) <= 28.0
		return inp
	if ball != null:
		var landX: float = ball.x
		var landY: float = ball.y
		if ball.vz < -1:
			var land := _sim_landing(g, ball, pZ, g.world.HALF_W, g.world.HALF_H)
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
		var edgeX: float = ballLimX * 0.68
		var edgeY: float = ballLimY * 0.68
		var padX := landX
		var padY := landY
		if tgtX != null and tgtY != null:
			# TOUJOURS VISER LE TROU (même quand la balle revient près d'un bord — la visée fold-aware
			# gère les rebonds). Avant, près du bord, le bot repoussait juste au centre sans jamais
			# enfiler un trou décentré → coincé. C'était LA cause des morts "coincé mur".
			var aim_z: float = wall["z"] if wall != null else (boss["z"] if boss != null else pZ + 1500.0)
			var dist_w: float = maxf(150.0, aim_z - pZ)
			var vz_cap: float = g._ball_speed_cap() if g.has_method("_ball_speed_cap") else C.MAX_VZ
			var vz_post: float = minf(vz_cap, maxf(C.INITIAL_VZ, absf(ball.vz)))
			# ANTICIPATION du trou MOBILE : la balle met `arrival` s à atteindre le mur ; on vise où le
			# trou SERA à cet instant (pas où il est). Indispensable avec les balles rapides.
			var arrival: float = dist_w / vz_post
			if wall != null:
				var gpf := Level.gate_gap(wall, g.time + arrival)
				# MURS ÉDITEUR (multi-ouvertures/formes/portes cycliques) : viser la MEILLEURE VRAIE
				# ouverture au moment de l'arrivée — gate_gap legacy ne connaît pas `holes`.
				if wall.get("holes") != null:
					var bo = _best_opening(wall, g.time + arrival, landX, landY, {"HALF_W": g.world.HALF_W, "HALF_H": g.world.HALF_H})
					if bo != null:
						gpf = bo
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
					# ANTI-TRICHE : contourner un SOLIDE indestructible sur la trajectoire, MAIS en restant
					# DANS le trou (clamp) → on ne pousse jamais la balle dans un solide sans perdre le passage.
					var dg := _dodge_obstacles(g, landX, landY, float(tgtX), float(tgtY), float(wall["z"]), pZ, arrival)
					var hhw: float = maxf(0.0, float(gpf["hw"]) - C.BALL_R)
					var hhh: float = maxf(0.0, float(gpf["hh"]) - C.BALL_R)
					tgtX = clampf(float(dg["x"]), float(gpf["x"]) - hhw, float(gpf["x"]) + hhw)
					tgtY = clampf(float(dg["y"]), float(gpf["y"]) - hhh, float(gpf["y"]) + hhh)
			# visée tenant compte des REBONDS sur parois (pré-image la plus proche → offset minimal).
			var wantVx: float = _aim_v(landX, tgtX, dist_w, vz_post, ballLimX)
			var wantVy: float = _aim_v(landY, tgtY, dist_w, vz_post, ballLimY)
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
				if landY > ballLimY * 0.9 and float(tgtY) < landY - 120.0:
					padY = minf(landY - 70.0, limY)
				elif landY < -ballLimY * 0.9 and float(tgtY) > landY + 120.0:
					padY = maxf(landY + 70.0, -limY)
			if tgtX != null:
				if landX > ballLimX * 0.9 and float(tgtX) < landX - 120.0:
					padX = minf(landX - 70.0, limX)
				elif landX < -ballLimX * 0.9 and float(tgtX) > landX + 120.0:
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
