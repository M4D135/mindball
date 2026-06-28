## DÉTECTEUR ROBUSTE DE TRICHE COULOIR — « le couloir DÉPASSE un obstacle solide pendant qu'une balle est
## BLOQUÉE côté proche et n'a JAMAIS franchi l'obstacle » (la plainte David : "ça rebondit, ça avance
## quand même et traverse l'obstacle"). Inspiré de tests/qa_cheat.gd mais RENFORCÉ sur deux axes :
##
##  1) MULTI-BALLES explicite : on compte le nb de balles présentes/actives au moment du flag, et combien
##     ont franchi (b.z > oz+R) — pour révéler le scénario "une balle franchit -> le cap se lève -> une
##     autre balle reste traînée à travers le plein".
##
##  2) ANTI-FAUX-POSITIF (clé du diagnostic) : le test NAÏF "b.z <= oz+BALL_R dans l'emprise" donne des
##     faux positifs. Une balle qui a DÉJÀ franchi l'obstacle (b.z monté >> oz), va taper un mur loin, puis
##     REVIENT et frôle la face LOIN de l'obstacle (b.z redescend sous oz+R d'~1 unité un seul tick) est
##     comptée à tort comme "bloquée côté proche". Elle est légitimement passée → le couloir a le droit
##     d'être devant. On suit donc, par (obstacle, balle), si la balle a franchi (b.z>oz+R) AU MOINS une
##     fois ; une triche RÉELLE n'est retenue que si la balle bloquée n'a JAMAIS franchi cet obstacle.
##
## On rapporte les DEUX compteurs (naïf vs réel) : l'écart EST l'explication de "qa_cheat dit 0 mais on
## voit des traversées" — ce sont des rebonds sur la face loin, pas des triches du couloir.
##
## Campagne : g.lives=200, multi+enemy, jusqu'à 220000 steps ou win/gameover. On teste plusieurs profils de
## bot (dont visée DROITE qui tape les obstacles + vitesse humaine) pour maximiser les coincements/multi-balles.
extends SceneTree

const Game := preload("res://core/game.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const InputState := preload("res://core/input_state.gd")
const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")

func _run(label: String, avoid: bool, human: bool) -> Dictionary:
	DemoBot.avoid_obstacles = avoid
	DemoBot.human_speed = human
	var g := Game.new()
	g.set_seed("RICOCHEY")
	g.enableMultiWalls = true
	g.enableEnemyPaddle = true
	g.start_game(1, 0.0)
	g.lives = 200

	var inp := InputState.new()
	var steps := 0
	var naive := 0            # flags du test naïf (b.z<=oz+R) — comme qa_cheat
	var real := 0             # flags STRICTS (la balle n'a JAMAIS franchi cet obstacle) = vraie triche
	var real_multi := 0       # parmi 'real', combien avec >=2 balles actives (cap levé par une autre)
	var logged := 0
	var seen_naive := {}      # okey -> déjà compté (anti-spam par obstacle)
	var seen_real := {}
	var max_stage := 1
	# crossed[okey] = { ball_ref: true } : cette balle a franchi (b.z>oz+R) cet obstacle au moins une fois
	var crossed := {}

	while steps < 220000:
		DemoBot.demo_input(g, inp)
		g.step(C.FIXED_DT, inp)
		steps += 1
		max_stage = maxi(max_stage, g.stage())

		var nb_active := 0
		for b in g.balls:
			if not b.stuck:
				nb_active += 1

		# (1) Mémorise "a franchi" pour chaque (obstacle solide, balle), à CHAQUE step — même si le couloir
		#     n'a pas encore atteint l'obstacle (la balle franchit bien en amont du couloir).
		for o in g.obstacles:
			if o.get("broken") or o.get("boss") != null or o.get("electric"):
				continue
			var oz0: float = float(o["z"])
			var okey0 := "%d|%s" % [int(round(oz0)), str(o.get("kind"))]
			for b in g.balls:
				if not b.stuck and b.z > oz0 + C.BALL_R:
					if not crossed.has(okey0):
						crossed[okey0] = {}
					crossed[okey0][b] = true

		# (2) Test triche : couloir au-delà du plan d'un obstacle solide ACTIF, balle côté proche dans l'emprise.
		for o in g.obstacles:
			if o.get("broken") or o.get("boss") != null or o.get("electric"):
				continue
			var oz: float = float(o["z"])
			if g.playerZ <= oz:
				continue
			if not Level.obstacle_active(o, g.time):
				continue
			# centre courant (track -> centre x = paddle.x, comme la collision réelle dans game.gd)
			var oc = {"x": g.paddle.x, "y": float(o["y"])} if o.get("track") else Level.obstacle_center(o, g.time)
			var cx := float(oc["x"]); var cy := float(oc["y"])
			var hw := float(o["w"]) / 2.0 + C.BALL_R
			var hh := float(o["h"]) / 2.0 + C.BALL_R
			var okey := "%d|%s" % [int(round(oz)), str(o.get("kind"))]

			var trapped_naive := 0     # balles côté proche dans l'emprise (test naïf)
			var trapped_real := 0      # idem MAIS n'ayant jamais franchi (vraie triche)
			var passed := 0            # balles ayant franchi côté loin (b.z>oz+R) maintenant
			var first_z := 0.0
			for b in g.balls:
				if b.stuck:
					continue
				if b.z > oz + C.BALL_R:
					passed += 1
					continue
				if not (absf(b.x - cx) < hw and absf(b.y - cy) < hh):
					continue
				trapped_naive += 1
				var has_crossed: bool = crossed.has(okey) and crossed[okey].has(b)
				if not has_crossed:
					if trapped_real == 0:
						first_z = b.z
					trapped_real += 1

			if trapped_naive > 0 and not seen_naive.has(okey):
				seen_naive[okey] = true
				naive += 1
			if trapped_real > 0 and not seen_real.has(okey):
				seen_real[okey] = true
				real += 1
				if nb_active >= 2:
					real_multi += 1
				if logged < 15:
					logged += 1
					print("[%s] TRICHE RÉELLE #%d stage=%d kind=%s playerZ=%.0f>oz=%.0f | balles=%d(act=%d) traînées=%d franchies=%d b.z=%.0f %s" % [
						label, real, g.stage(), str(o.get("kind")), g.playerZ, oz, g.balls.size(), nb_active,
						trapped_real, passed, first_z, ("<<< MULTI-BALLES" if nb_active >= 2 else "")])

		if g.status == "win" or g.status == "gameover":
			break
	return {"naive": naive, "real": real, "real_multi": real_multi, "steps": steps, "stage": max_stage, "status": g.status}

func _initialize() -> void:
	# Profils de bot : du plus "honnête" (vise la marge libre, raquette parfaite) au plus "humain" (vise
	# droit -> tape les obstacles, raquette à vitesse finie -> coince, multi-balles vivantes).
	var cfgs := [
		{"label": "HONEST(avoid,teleport)", "avoid": true, "human": false},
		{"label": "STRAIGHT(no-avoid,teleport)", "avoid": false, "human": false},
		{"label": "HUMAN(no-avoid,human-speed)", "avoid": false, "human": true},
		{"label": "HUMAN_AVOID(avoid,human-speed)", "avoid": true, "human": true},
	]
	var tot_real := 0
	var tot_naive := 0
	for cfg in cfgs:
		var r = _run(cfg["label"], cfg["avoid"], cfg["human"])
		tot_real += int(r["real"]); tot_naive += int(r["naive"])
		print(">>> %s : NAÏF=%d | TRICHE RÉELLE=%d (dont %d multi-balles) | %d steps, stage %d, status=%s" % [
			cfg["label"], r["naive"], r["real"], r["real_multi"], r["steps"], r["stage"], r["status"]])
		print("---------------------------------------------------------")
	print("=========================================================")
	print("TOTAL : %d flags NAÏFS, %d TRICHES RÉELLES (couloir traîne une balle JAMAIS franchie)" % [tot_naive, tot_real])
	if tot_real == 0:
		print("VERDICT: AUCUNE triche couloir réelle. Le cap _advance_forward tient.")
		print("         Les %d flags NAÏFS sont des FAUX POSITIFS : balle DÉJÀ franchie qui revient frôler la" % tot_naive)
		print("         face LOIN de l'obstacle (rebond sur un mur derrière) — pas une traversée du couloir.")
	else:
		print("VERDICT: TRICHE CONFIRMÉE — le couloir dépasse un obstacle solide avec une balle jamais franchie.")
	quit()
