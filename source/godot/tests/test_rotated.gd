## OBJETS PIVOTÉS 3 AXES (éditeur) : la collision OBB est ÉTANCHE (la balle ne pénètre jamais un
## volume incliné), le rebond a lieu, le cassable pivoté s'entame ; AIMANT LIBRE : attraction vers
## SON point (x,y) ; normalisation des nouveaux champs (rx/ry obstacles ; x/y/rot/size/thick aimants).
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const Level := preload("res://core/level.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const InputState := preload("res://core/input_state.gd")

var ok := true

func _fail(m: String) -> void:
	ok = false
	printerr("  ❌ " + m)

func _mk(pack: Dictionary) -> Game:
	var g := Game.new()
	g.set_seed("ROTTEST")
	g.start_game(1, 0.0)
	g.set_editor_pack(EditorLevel.normalize_pack(pack))
	g.editor_rebuild()
	g.lives = 99
	g.status = "playing"
	return g

## Pénétration dans la coque OBB élargie de +BALL_R (négatif/0 = dehors ou sur la coque).
func _obb_depth(o: Dictionary, bx: float, by: float, bz: float) -> float:
	var od: float = maxf(10.0, float(o.get("d", 0.0)))
	var cz: float = float(o["z"]) + od * 0.5
	var B := Level.rot_basis(float(o.get("rx", 0.0)), float(o.get("ry", 0.0)), float(o.get("angle", 0.0)))
	var lp: Vector3 = B.transposed() * Vector3(bx - float(o["x"]), by - float(o["y"]), bz - cz)
	var hw: float = float(o["w"]) * 0.5 + C.BALL_R
	var hh: float = float(o["h"]) * 0.5 + C.BALL_R
	var hd: float = od * 0.5 + C.BALL_R
	return minf(hw - absf(lp.x), minf(hh - absf(lp.y), hd - absf(lp.z)))

func _initialize() -> void:
	var inp := InputState.new()

	# --- 1. PANNEAU INCLINÉ (rx=40, ry=25) : tir frontal → REBOND (vz s'inverse), pas de traversée ---
	var pack1 := {"levels": [{"obstacles": [{"id": "o", "z": 2200.0, "x": 0.0, "y": 0.0, "w": 500.0, "h": 500.0, "d": 60.0, "rx": 40.0, "ry": 25.0}]}]}
	var g1 := _mk(pack1)
	var o1: Dictionary = g1.obstacles[0]
	var b1 = g1.balls[0]
	b1.stuck = false
	b1.x = 0.0; b1.y = 0.0; b1.z = 900.0
	b1.vx = 0.0; b1.vy = 0.0; b1.vz = 1900.0
	var bounced := false
	var maxpen := -1e9
	for _i in range(360):
		g1.step(C.FIXED_DT, inp)
		maxpen = maxf(maxpen, _obb_depth(o1, b1.x, b1.y, b1.z))
		if b1.vz < 0.0:
			bounced = true
	if not bounced:
		_fail("panneau incliné : la balle n'a jamais rebondi (vz jamais < 0)")
	if maxpen > 6.0:
		_fail("panneau incliné : pénétration %.1f > 6 dans la coque OBB (traversée !)" % maxpen)

	# --- 2. BALAYAGE multi-angles : 24 tirs déterministes, jamais de pénétration profonde, jamais de NaN ---
	var pack2 := {"levels": [{"obstacles": [{"id": "o", "z": 2400.0, "x": 40.0, "y": -60.0, "w": 460.0, "h": 420.0, "d": 120.0, "rx": -55.0, "ry": 35.0, "angle": 20.0}]}]}
	var worst := -1e9
	for k in range(24):
		var g2 := _mk(pack2)
		var o2: Dictionary = g2.obstacles[0]
		var b2 = g2.balls[0]
		b2.stuck = false
		b2.x = -300.0 + 600.0 * float(k % 6) / 5.0
		b2.y = -350.0 + 700.0 * float(k / 6) / 3.0
		b2.z = 1100.0
		b2.vx = sin(float(k) * 1.7) * 500.0
		b2.vy = cos(float(k) * 2.3) * 500.0
		b2.vz = 1500.0 + 700.0 * fmod(float(k) * 0.37, 1.0)
		for _i in range(420):
			g2.step(C.FIXED_DT, inp)
			worst = maxf(worst, _obb_depth(o2, b2.x, b2.y, b2.z))
		if is_nan(b2.x) or is_nan(b2.y) or is_nan(b2.z) or is_nan(b2.vz):
			_fail("balayage %d : NaN dans l'état de la balle" % k)
	if worst > 6.0:
		_fail("balayage : pénétration max %.1f > 6 dans la coque OBB" % worst)

	# --- 3. CASSABLE PIVOTÉ : 3 impacts → cassé (hp décrémenté par le containment OBB) ---
	var pack3 := {"levels": [{"obstacles": [{"id": "o", "z": 2000.0, "x": 0.0, "y": 0.0, "w": 600.0, "h": 700.0, "d": 80.0, "rx": 30.0, "cassable": true, "hp": 3}]}]}
	var g3 := _mk(pack3)
	var o3: Dictionary = g3.obstacles[0]
	var b3 = g3.balls[0]
	b3.stuck = false
	for hitn in range(3):
		b3.x = 0.0; b3.y = 0.0; b3.z = 1000.0
		b3.vx = 0.0; b3.vy = 0.0; b3.vz = 1900.0
		for _i in range(240):
			g3.step(C.FIXED_DT, inp)
			if b3.vz < 0.0:
				break
		if bool(o3.get("broken", false)):
			break
	if not bool(o3.get("broken", false)):
		_fail("cassable pivoté : pas cassé après 3 impacts (hp restant : %s)" % str(o3.get("hp")))

	# --- 4. AIMANT LIBRE : attire vers SON point (x=300, y=-260), pas vers une paroi ---
	var pack4 := {"levels": [{"magnets": [{"id": "m", "z": 1500.0, "x": 300.0, "y": -260.0, "zr": 500.0, "strength": 1800.0}]}]}
	var g4 := _mk(pack4)
	var b4 = g4.balls[0]
	b4.stuck = false
	b4.x = -200.0; b4.y = 200.0; b4.z = 1500.0
	b4.vx = 0.0; b4.vy = 0.0; b4.vz = 60.0
	for _i in range(40):
		g4.step(C.FIXED_DT, inp)
	if b4.vx <= 50.0:
		_fail("aimant libre : vx=%.0f devrait tirer FORT vers x=300 (point, pas paroi)" % b4.vx)
	if b4.vy >= -50.0:
		_fail("aimant libre : vy=%.0f devrait tirer vers y=-260" % b4.vy)

	# --- 5. NORMALISATION : défauts dérivés du côté + clamps des nouveaux champs ---
	var np := EditorLevel.normalize_pack({"levels": [{
		"magnets": [{"id": "m", "z": 900.0, "side": 1}],
		"obstacles": [{"id": "o", "z": 900.0, "rx": 500.0, "ry": -777.0}],
	}]})
	var nm: Dictionary = np["levels"][0]["magnets"][0]
	if absf(float(nm["x"]) - float(C.HALF_W_PORTRAIT)) > 0.01 or absf(float(nm["rz"]) + 90.0) > 0.01:
		_fail("normalize aimant side=1 : attendu x=+HALF_W rz=-90 (face brillante côté couloir), obtenu x=%s rz=%s" % [str(nm["x"]), str(nm["rz"])])
	if absf(float(nm["size"]) - 1.0) > 0.01 or absf(float(nm["thick"]) - 44.0) > 0.01:
		_fail("normalize aimant : défauts size=1/thick=44 attendus")
	var no: Dictionary = np["levels"][0]["obstacles"][0]
	if absf(float(no["rx"]) - 180.0) > 0.01 or absf(float(no["ry"]) + 180.0) > 0.01:
		_fail("normalize obstacle : rx/ry doivent clamper à ±180 (obtenu %s / %s)" % [str(no["rx"]), str(no["ry"])])
	# passthrough cœur : le chunk du niveau porte bien x/rot/size/thick sur l'aimant
	var dims := {"HALF_W": float(C.HALF_W), "HALF_H": float(C.HALF_H)}
	var ch := EditorLevel.level_to_chunk(np["levels"][0], 0, dims)
	var cm: Dictionary = ch["magnets"][0]
	if not cm.has("x") or not cm.has("thick") or not cm.has("rz"):
		_fail("level_to_chunk : l'aimant doit porter x/rz/thick pour le rendu volumique")

	# --- 6. SPHÈRE : rebond frontal + jamais de pénétration (12 tirs) ---
	var packS := {"levels": [{"obstacles": [{"id": "o", "z": 2200.0, "x": 0.0, "y": 0.0, "w": 400.0, "h": 400.0, "d": 400.0, "shape": "sphere"}]}]}
	var worstS := -1e9
	var bouncedS := false
	for k in range(12):
		var gS := _mk(packS)
		var oS: Dictionary = gS.obstacles[0]
		var bS = gS.balls[0]
		bS.stuck = false
		bS.x = -240.0 + 480.0 * float(k) / 11.0
		bS.y = 120.0 - 240.0 * float(k) / 11.0
		bS.z = 1100.0
		bS.vx = sin(float(k)) * 300.0
		bS.vy = cos(float(k)) * 300.0
		bS.vz = 1700.0
		for _i in range(420):
			gS.step(C.FIXED_DT, inp)
			var u := Vector3((bS.x - 0.0) / 240.0, (bS.y - 0.0) / 240.0, (bS.z - 2400.0) / 240.0)
			worstS = maxf(worstS, 1.0 - u.length())   # >0 = DANS la coquille (200/2+40=240 par axe)
			if bS.vz < 0.0:
				bouncedS = true
	if worstS > 0.06:
		_fail("sphère : pénétration relative %.3f > 0.06 (traversée de la coquille)" % worstS)
	if not bouncedS:
		_fail("sphère : aucun rebond détecté sur 12 tirs frontaux")

	# --- 7. CÔNE pivoté : balayage anti-tunnel ---
	var packC := {"levels": [{"obstacles": [{"id": "o", "z": 2300.0, "x": 0.0, "y": 0.0, "w": 440.0, "h": 440.0, "d": 300.0, "shape": "cone", "rx": 30.0}]}]}
	for k in range(10):
		var gC := _mk(packC)
		var bC = gC.balls[0]
		bC.stuck = false
		bC.x = -200.0 + 400.0 * float(k) / 9.0
		bC.y = 0.0
		bC.z = 1200.0
		bC.vx = 0.0; bC.vy = sin(float(k)) * 400.0; bC.vz = 1800.0
		for _i in range(420):
			gC.step(C.FIXED_DT, inp)
			if is_nan(bC.x) or is_nan(bC.z):
				_fail("cône : NaN au tir %d" % k)
				break

	# --- 8. VA-ET-VIENT A→B : positions exactes aux instants clés (trajet 2 s, pause 0.5 s) ---
	var oab := {"x": -200.0, "y": 0.0, "x2": 200.0, "y2": 300.0, "travel_t": 2.0, "pause_t": 0.5, "phase": 0.0}
	var pA: Dictionary = Level.obstacle_center(oab, 0.0)
	var pB: Dictionary = Level.obstacle_center(oab, 2.0)
	var pBp: Dictionary = Level.obstacle_center(oab, 2.3)   # dans la PAUSE en B
	var pR: Dictionary = Level.obstacle_center(oab, 3.5)    # à mi-retour
	var pA2: Dictionary = Level.obstacle_center(oab, 5.0)   # cycle complet (2+0.5)*2 → retour en A
	if absf(float(pA["x"]) + 200.0) > 0.01 or absf(float(pB["x"]) - 200.0) > 0.01 or absf(float(pB["y"]) - 300.0) > 0.01:
		_fail("A→B : extrémités fausses (A=%s B=%s)" % [str(pA), str(pB)])
	if absf(float(pBp["x"]) - 200.0) > 0.01:
		_fail("A→B : pas de pause en B (x=%s à t=2.3)" % str(pBp["x"]))
	if absf(float(pR["x"])) > 1.0 or absf(float(pR["y"]) - 150.0) > 1.0:
		_fail("A→B : mi-retour attendu (0,150), obtenu (%s,%s)" % [str(pR["x"]), str(pR["y"])])
	if absf(float(pA2["x"]) + 200.0) > 0.01:
		_fail("A→B : cycle 5 s ne revient pas en A (x=%s)" % str(pA2["x"]))

	# --- 9. NORMALIZE formes/verrou/A→B : défauts + passage conditionnel au cœur ---
	var np2 := EditorLevel.normalize_pack({"levels": [{"obstacles": [
		{"id": "a", "z": 900.0, "shape": "sphere"},
		{"id": "b", "z": 1800.0, "x": 100.0, "y": 50.0},
	]}]})
	var oa: Dictionary = np2["levels"][0]["obstacles"][0]
	var ob: Dictionary = np2["levels"][0]["obstacles"][1]
	if String(oa["shape"]) != "sphere" or bool(oa["locked"]) or String(ob["shape"]) != "box":
		_fail("normalize : shape/locked par défaut incorrects")
	if absf(float(ob["x2"]) - 100.0) > 0.01 or absf(float(ob["y2"]) - 50.0) > 0.01:
		_fail("normalize : x2/y2 doivent défaut = position (A=B → immobile)")
	var ch2 := EditorLevel.level_to_chunk(np2["levels"][0], 0, dims)
	if ch2["obstacles"][1].get("x2") != null:
		_fail("to_core : x2 ne doit PAS partir au cœur quand le mode n'est pas move_ab")

	# --- 10. LIGNE D'ARRIVÉE : la franchir = WIN ; base de niveau appliquée au chunk ---
	var packF := {"levels": [{"span": 7200.0, "finishes": [{"id": "f", "z": 3000.0}]}, {"finishes": [{"id": "f2", "z": 500.0}]}]}
	var npF := EditorLevel.normalize_pack(packF)
	var chF := EditorLevel.level_to_chunk(npF["levels"][1], 1, dims, 7200.0)
	if absf(float(chF["finishes"][0]["z"]) - 7700.0) > 0.01:
		_fail("finish : base de niveau non appliquée (attendu 7700, obtenu %s)" % str(chF["finishes"][0]["z"]))
	var gF := _mk(packF)
	if gF.finishes.size() != 2:
		_fail("finish : editor_rebuild doit charger 2 arrivées (obtenu %d)" % gF.finishes.size())
	var bF = gF.balls[0]
	bF.stuck = false
	bF.x = 0.0; bF.y = 0.0; bF.z = 3200.0; bF.vz = 900.0   # balle DEVANT l'arrivée → l'avance n'est pas capée
	gF.playerZ = 2900.0
	var inpF := InputState.new()
	inpF.advance = true
	inpF.throttle = 1.0
	var won := false
	for _i in range(600):
		gF.step(C.FIXED_DT, inpF)
		bF.z = maxf(bF.z, gF.playerZ + 300.0)   # garde la balle devant (on teste l'ARCHE, pas le bot)
		if String(gF.status) == "win":
			won = true
			break
	if not won:
		_fail("finish : franchir la ligne d'arrivée (playerZ=%.0f ≥ 3000) devrait donner WIN (status=%s)" % [gF.playerZ, gF.status])

	# --- 11. OUVERTURES FORMÉES : rond passe au centre, bloque au coin du rect englobant ; triangle idem ---
	var opR := {"x": 0.0, "y": 0.0, "hw": 130.0, "hh": 130.0, "shape": "round"}
	if not Level.opening_admits(opR, 0.0, 0.0, C.BALL_R):
		_fail("rond : la balle doit passer au CENTRE")
	if Level.opening_admits(opR, 95.0, -95.0, C.BALL_R):
		_fail("rond : le COIN du rect englobant est du PLEIN (l'ellipse ne couvre pas le coin)")
	var opT := {"x": 0.0, "y": 0.0, "hw": 150.0, "hh": 150.0, "shape": "triangle"}
	if not Level.opening_admits(opT, 0.0, 60.0, C.BALL_R):
		_fail("triangle : passe vers le bas-centre (large)")
	if Level.opening_admits(opT, 120.0, -120.0, C.BALL_R):
		_fail("triangle : le coin HAUT-DROIT est hors du triangle (pointe en haut)")
	# collision INTÉGRÉE : mur avec UNE ouverture ronde — la balle tirée sur le coin englobant REBONDIT
	var packH := {"levels": [{"gates": [{"id": "g", "z": 2200.0, "holes": [{"x": 0.0, "y": 0.0, "w": 300.0, "h": 300.0, "shape": "round"}]}]}]}
	var gH := _mk(packH)
	var bH = gH.balls[0]
	bH.stuck = false
	bH.x = 110.0; bH.y = -110.0; bH.z = 1400.0   # vise le coin du rect englobant = PLEIN pour un rond
	bH.vx = 0.0; bH.vy = 0.0; bH.vz = 1800.0
	var bouncedH := false
	for _i in range(300):
		gH.step(C.FIXED_DT, inp)
		if bH.vz < 0.0:
			bouncedH = true
			break
	if not bouncedH:
		_fail("rond : la balle a TRAVERSÉ le coin plein du rect englobant (z=%.0f)" % bH.z)
	var gH2 := _mk(packH)
	var bH2 = gH2.balls[0]
	bH2.stuck = false
	bH2.x = 0.0; bH2.y = 0.0; bH2.z = 1400.0
	bH2.vx = 0.0; bH2.vy = 0.0; bH2.vz = 1800.0
	var zmax := 0.0
	for _i in range(300):
		gH2.step(C.FIXED_DT, inp)
		zmax = maxf(zmax, bH2.z)   # elle rebondit ensuite sur la limite « far » et REVIENT (normal)
	if zmax < 2300.0:
		_fail("rond : la balle doit PASSER au centre (zmax=%.0f)" % zmax)

	# --- 12. ROTATION DES OUVERTURES : le test tourne avec la forme ---
	var opRot := {"x": 0.0, "y": 0.0, "hw": 200.0, "hh": 60.0, "shape": "rect", "rot": 90.0}
	if not Level.opening_admits(opRot, 0.0, 150.0, C.BALL_R):
		_fail("rect pivoté 90° : le grand axe est VERTICAL, (0,150) doit passer")
	if Level.opening_admits(opRot, 150.0, 0.0, C.BALL_R):
		_fail("rect pivoté 90° : (150,0) est HORS du rect vertical")
	var opT180 := {"x": 0.0, "y": 0.0, "hw": 150.0, "hh": 150.0, "shape": "triangle", "rot": 180.0}
	if not Level.opening_admits(opT180, 0.0, -60.0, C.BALL_R):
		_fail("triangle pivoté 180° (pointe en bas) : le HAUT est large, (0,-60) doit passer")
	if Level.opening_admits(opT180, 120.0, 120.0, C.BALL_R):
		_fail("triangle pivoté 180° : le coin BAS-DROIT est hors de la forme")
	var pcT: Vector2 = Level.opening_pass_center(opT180)
	if absf(pcT.y + 50.0) > 0.5:
		_fail("pass_center triangle 180° : centroïde attendu à y=-50 (obtenu %.1f)" % pcT.y)

	# --- 13. ANTI-ÉCRASEMENT (la « triche » : boule pressée au mur + avance à fond → traversait) ---
	# Mur avec un petit trou en coin, marqué CLEARED ; la balle LIBRE rebondit sur le PLEIN pendant
	# qu'on avance à fond : la balle ne doit JAMAIS se retrouver de l'autre côté du plein (elle peut
	# être perdue/récollée — honnête — mais pas téléportée à travers).
	var packQ := {"levels": [{"gates": [{"id": "g", "z": 2600.0, "holes": [{"x": -280.0, "y": -400.0, "w": 130.0, "h": 130.0}]}]}]}
	var gQ := _mk(packQ)
	gQ.gates[0]["cleared"] = true
	var bQ = gQ.balls[0]
	bQ.stuck = false
	bQ.x = 200.0; bQ.y = 200.0; bQ.z = 2400.0
	bQ.vx = 0.0; bQ.vy = 0.0; bQ.vz = 1600.0
	var inpQ := InputState.new()
	inpQ.advance = true
	inpQ.throttle = 1.0
	for _i in range(1440):
		gQ.step(C.FIXED_DT, inpQ)
		if not bQ.stuck:
			bQ.x = 200.0; bQ.y = 200.0   # le « bot » maintient la balle face au plein (pousse au max)
			if bQ.vz < 0.0 and bQ.z < 2500.0:
				bQ.vz = 1600.0            # et la renvoie sans cesse contre le mur
		if not bQ.stuck and bQ.z > 2601.0 and bQ.z < 2680.0:
			_fail("écrasement : la balle a TRAVERSÉ le plein du mur cleared (z=%.0f)" % bQ.z)
			break
	# BALLE COLLÉE devant un mur franchi : le couloir ATTEND (pas de traversée raquette-balle collée)
	var gQ3 := _mk(packQ)
	gQ3.gates[0]["cleared"] = true
	var bQ3 = gQ3.balls[0]   # collée à la raquette (état de départ)
	for _i in range(600):
		gQ3.step(C.FIXED_DT, inpQ)
	if bQ3.stuck and gQ3.playerZ > 2600.0 - float(C.GATE_MARGIN) + 2.0:
		_fail("balle collée : le couloir a traversé un mur cleared avec la balle sur la raquette (playerZ=%.0f)" % gQ3.playerZ)
	# ...et la LIBÉRATION marche : balle passée derrière → l'avance franchit le mur
	var gQ2 := _mk(packQ)
	gQ2.gates[0]["cleared"] = true
	var bQ2 = gQ2.balls[0]
	bQ2.stuck = false
	bQ2.x = 0.0; bQ2.y = 0.0; bQ2.z = 3400.0; bQ2.vz = 900.0
	for _i in range(1400):
		gQ2.step(C.FIXED_DT, inpQ)
		if not bQ2.stuck and bQ2.z < 3000.0:
			bQ2.z = 3400.0; bQ2.vz = 900.0
	if gQ2.playerZ < 2700.0:
		_fail("libération : balle passée mais le couloir n'avance plus (playerZ=%.0f)" % gQ2.playerZ)

	if ok:
		print("✅ ROTATED OK (OBB étanche multi-angles + rebond + cassable + aimant-point + normalize)")
		quit(0)
	else:
		quit(1)
