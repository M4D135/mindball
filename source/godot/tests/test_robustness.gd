## Test HEADLESS de ROBUSTESSE (trous de couverture identifiés par l'analyse).
##   A) Reproductibilité : deux Game fraîches, mêmes inputs/ticks → état sérialisé IDENTIQUE
##      (valide le refactor 1.B : tick-pur + temps calculé). C'est le filet qui manque au golden TS.
##   B) Collisions ciblées : gate (trou vs plein), obstacle (rebond), pierce (destruction),
##      brick-wall (percée → cleared), gate iris (ouverture variable).
##   C) Bornes hash_seed / stagecode : vide, index 0/MAX, invalide, chaîne très longue.
## Lancer : Godot --headless --path . --script res://tests/test_robustness.gd
extends SceneTree

const Game := preload("res://core/game.gd")
const Level := preload("res://core/level.gd")
const RNG := preload("res://core/rng.gd")
const StageCode := preload("res://core/stagecode.gd")
const InputState := preload("res://core/input_state.gd")
const C := preload("res://core/constants.gd")

var _ok := true

func _fail(msg: String) -> void:
	_ok = false
	printerr("  ❌ " + msg)

# ---------- A) Reproductibilité ----------
## Sérialise un sous-ensemble DÉTERMINISTE de l'état (positions/vitesses/compteurs ; pas les
## Arrays de gates/obstacles qui sont des refs partagées — leur contenu est validé par les goldens).
func _snapshot(g: Game) -> String:
	var b = g.balls[0] if g.balls.size() > 0 else null
	var bx: float = b.x if b != null else 0.0
	var by: float = b.y if b != null else 0.0
	var bz: float = b.z if b != null else 0.0
	var bvx: float = b.vx if b != null else 0.0
	var bvy: float = b.vy if b != null else 0.0
	var bvz: float = b.vz if b != null else 0.0
	return "%.3f|%.3f,%.3f,%.3f|%.1f,%.1f,%.1f|s=%d|l=%d|st=%d|nb=%d|t=%d|ps=%d" % [
		g.time, g.playerZ, g.paddle.x, g.paddle.y, bx, by, bz, g.score, g.lives,
		g._ticks, g.balls.size(), 0 if b == null else (1 if b.stuck else 0), g._prevStage]

func _reproducibility() -> void:
	var n := 600
	var inputs := []
	# Génère une suite d'inputs déterministe (paddle qui bouge + throttle variable + lancers).
	var r := RNG.new(12345)
	for _i in range(n):
		var inp := InputState.new()
		inp.paddleX = clampf(sin(_i * 0.13) * 0.8 + (r.next() - 0.5) * 0.2, -1.0, 1.0)
		inp.paddleY = clampf(cos(_i * 0.11) * 0.7, -1.0, 1.0)
		inp.throttle = 1.0 if (_i % 3 != 0) else 0.0
		inputs.append(inp)
	var g1 := Game.new(); g1.set_seed("RICOCHEY"); g1.start_game(1, 0.0)
	var g2 := Game.new(); g2.set_seed("RICOCHEY"); g2.start_game(1, 0.0)
	# NOTE : step() réinitialise les fronts de inp (launch/restart/...). On utilise DONC deux InputState
	# distincts remplis des mêmes valeurs (sinon g2 ne recevrait jamais le front de lancement).
	for i in range(n):
		var src: InputState = inputs[i]
		var i1 := InputState.new()
		i1.paddleX = src.paddleX; i1.paddleY = src.paddleY; i1.throttle = src.throttle
		i1.launch = (g1.status == "ready")
		var i2 := InputState.new()
		i2.paddleX = src.paddleX; i2.paddleY = src.paddleY; i2.throttle = src.throttle
		i2.launch = (g2.status == "ready")
		g1.step(C.FIXED_DT, i1)
		g2.step(C.FIXED_DT, i2)
	var s1 := _snapshot(g1)
	var s2 := _snapshot(g2)
	if s1 != s2:
		_fail("reproductibilité : 2 runs identiques divergent\n    g1=%s\n    g2=%s" % [s1, s2])
	else:
		print("  ✓ reproductibilité : 2 runs (mêmes seed+inputs) → état IDENTIQUE (stage %d, score %d)" % [g1.stage(), g1.score])

# ---------- B) Collisions ciblées ----------
func _gate_hole_passthrough() -> void:
	# Un gate centré avec un grand trou : une bille tirée tout droit doit PASSER (vz inchangé > 0).
	var g := Game.new(); g.set_seed("RICOCHEY"); g.start_game(1, 0.0)
	g.status = "playing"
	var b: Variant = g.balls[0]
	b.stuck = false; b.x = 0.0; b.y = 0.0; b.z = g.playerZ + 10.0
	b.vx = 0.0; b.vy = 0.0; b.vz = 1500.0
	# gate à trou large centré juste devant
	g.gates = [Level._gate({"z": g.playerZ + 800.0, "holeX": 0.0, "holeY": 0.0, "holeW": 600.0, "holeH": 600.0, "kind": "hole"})]
	g.obstacles = []; g.magnets = []; g.powerups = []
	var vz0: float = b.vz
	# avance la bille jusqu'à dépasser le gate (~800u à 1500u/s ≈ 0.53s ≈ 64 ticks à FIXED_DT)
	for _i in range(80):
		g._substep(C.FIXED_DT, InputState.new())
	if b.vz <= 0.0 and b.z < float(g.gates[0]["z"]):
		_fail("gate trou : bille rebondie alors qu'elle devait PASSER (vz=%.1f z=%.0f gate=%.0f)" % [b.vz, b.z, float(g.gates[0]["z"])])
	elif not g.gates[0].get("cleared"):
		_fail("gate trou : bille passée mais gate non marquée cleared")
	elif float(g.gates[0]["z"]) - g.playerZ <= 0.0:
		_fail("gate trou : gate cleared déjà derrière la caméra, impossible de vérifier le maintien rendu")
	else:
		print("  ✓ gate trou : la bille franchit l'ouverture, gate cleared mais conservée devant la caméra (vz=%.1f, z=%.0f)" % [b.vz, b.z])

func _gate_solid_rebound() -> void:
	# Un gate PLEIN (trou minuscule hors axe) : la bille tirée au centre doit REBONDIR (vz < 0).
	var g := Game.new(); g.set_seed("RICOCHEY"); g.start_game(1, 0.0)
	g.status = "playing"
	var b: Variant = g.balls[0]
	b.stuck = false; b.x = 0.0; b.y = 0.0; b.z = g.playerZ + 10.0
	b.vx = 0.0; b.vy = 0.0; b.vz = 1500.0
	# trou décentré loin de la bille (x=300) : la bille au centre tape le plein
	g.gates = [Level._gate({"z": g.playerZ + 800.0, "holeX": 300.0, "holeY": 300.0, "holeW": 60.0, "holeH": 60.0, "kind": "hole"})]
	g.obstacles = []; g.magnets = []; g.powerups = []
	for _i in range(80):
		g._substep(C.FIXED_DT, InputState.new())
	if b.vz > 0.0 and b.z > float(g.gates[0]["z"]):
		_fail("gate plein : bille a traversé alors qu'elle devait REBONDIR (vz=%.1f z=%.0f)" % [b.vz, b.z])
	else:
		print("  ✓ gate plein : la bille rebondit (vz=%.1f, z=%.0f)" % [b.vz, b.z])

func _cleared_gate_still_collides() -> void:
	# Régression visuel/physique : un gate cleared reste rendu jusqu'au passage caméra ; tant qu'il est visible,
	# il doit rester solide dans ses parties pleines. Sinon la bille traverse un mur dessiné.
	var g := Game.new(); g.set_seed("RICOCHEY"); g.start_game(1, 0.0)
	g.status = "playing"
	var b: Variant = g.balls[0]
	b.stuck = false; b.x = 0.0; b.y = 0.0; b.z = g.playerZ + 10.0
	b.vx = 0.0; b.vy = 0.0; b.vz = 1500.0
	var wall := Level._gate({"z": g.playerZ + 800.0, "holeX": 300.0, "holeY": 300.0, "holeW": 60.0, "holeH": 60.0, "kind": "hole", "cleared": true})
	g.gates = [wall]
	g.obstacles = []; g.magnets = []; g.powerups = []
	for _i in range(80):
		g._substep(C.FIXED_DT, InputState.new())
	if b.vz > 0.0 and b.z > float(wall["z"]):
		_fail("gate cleared visible : bille a traversé le plein d'un mur encore rendu (vz=%.1f z=%.0f wall=%.0f)" % [b.vz, b.z, float(wall["z"])])
	elif not wall.get("cleared"):
		_fail("gate cleared visible : le statut cleared ne doit pas être perdu")
	else:
		print("  ✓ gate cleared visible : le plein reste solide, pas de traversée fantôme (vz=%.1f)" % b.vz)

func _gate_swept_xy_rebound() -> void:
	# Régression anti-tunnel : la bille traverse le plan du gate ENTRE deux ticks avec une forte vitesse X.
	# Le test doit utiliser la position interpolée AU PLAN, pas une extrapolation depuis la position finale.
	var g := Game.new(); g.set_seed("RICOCHEY"); g.start_game(1, 0.0)
	g.status = "playing"
	g.gates = [Level._gate({"z": C.MAX_VZ * C.FIXED_DT * 0.5, "holeX": -35.0, "holeY": 0.0,
		"holeW": 50.0, "holeH": 960.0, "kind": "slide", "axis": "x", "amp": 0.0, "period": 3.0})]
	g.obstacles = []; g.magnets = []; g.powerups = []
	var b: Variant = g.balls[0]
	b.stuck = false; b.x = -50.0; b.y = 0.0; b.z = 0.0
	b.vx = 1200.0; b.vy = 0.0; b.vz = C.MAX_VZ
	g._substep(C.FIXED_DT, InputState.new())
	if b.vz > 0.0 or g.gates[0].get("cleared"):
		_fail("gate swept XY : bille passée par extrapolation latérale (x %.1f→%.1f, vz=%.1f, cleared=%s)" % [b._prevX, b.x, b.vz, str(g.gates[0].get("cleared"))])
	else:
		print("  ✓ gate swept XY : le plein rebondit malgré la vitesse latérale (vz=%.1f)" % b.vz)

func _obstacle_swept_xy_rebound() -> void:
	# Même garde-fou pour les obstacles : un contact par le rayon de la bille au milieu du tick ne doit pas
	# être raté parce que la position finale est déjà sortie de l'empreinte.
	var g := Game.new(); g.set_seed("RICOCHEY"); g.start_game(1, 0.0)
	g.status = "playing"
	g.gates = []
	g.obstacles = [Level._obs({"z": C.MAX_VZ * C.FIXED_DT * 0.5, "x": 0.0, "y": 0.0, "w": 2.0, "h": 400.0})]
	g.magnets = []; g.powerups = []
	var b: Variant = g.balls[0]
	b.stuck = false; b.x = 15.5; b.y = 0.0; b.z = 0.0
	b.vx = 1200.0; b.vy = 0.0; b.vz = C.MAX_VZ
	g._substep(C.FIXED_DT, InputState.new())
	if b.vz > 0.0 and b.z > float(g.obstacles[0]["z"]):
		_fail("obstacle swept XY : bille a tunnelé l'obstacle fin (x %.1f→%.1f, z=%.1f, vz=%.1f)" % [b._prevX, b.x, b.z, b.vz])
	else:
		print("  ✓ obstacle swept XY : contact latéral interpolé, rebond OK (vz=%.1f)" % b.vz)

func _obstacle_before_gate_same_tick() -> void:
	# Obstacle et gate quasi collés dans le même substep : le gate derrière ne doit pas rebondir d'abord puis
	# faire croire à l'obstacle que la bille revient depuis l'arrière, ce qui l'éjecterait côté fond.
	var g := Game.new(); g.set_seed("RICOCHEY"); g.start_game(1, 0.0)
	g.status = "playing"
	var oz := C.MAX_VZ * C.FIXED_DT * 0.66
	g.obstacles = [Level._obs({"z": oz, "x": 0.0, "y": 0.0, "w": 500.0, "h": 500.0})]
	g.gates = [Level._gate({"z": oz + 8.0, "holeX": 300.0, "holeY": 300.0, "holeW": 40.0, "holeH": 40.0, "kind": "slide", "axis": "x", "amp": 0.0, "period": 3.0})]
	g.magnets = []; g.powerups = []
	var b: Variant = g.balls[0]
	b.stuck = false; b.x = 0.0; b.y = 0.0; b.z = 0.0
	b.vx = 0.0; b.vy = 0.0; b.vz = C.MAX_VZ
	g._substep(C.FIXED_DT, InputState.new())
	if b.vz > 0.0 or b.z > oz:
		_fail("double plan obstacle→gate : bille éjectée côté fond (z=%.1f oz=%.1f vz=%.1f)" % [b.z, oz, b.vz])
	else:
		print("  ✓ double plan obstacle→gate : l'obstacle garde la bille côté joueur (z=%.1f, vz=%.1f)" % [b.z, b.vz])

func _pierce_destroys_obstacle() -> void:
	# pierce actif : un obstacle (non-boss) doit être DÉTRUIT en un seul passage et disparaître du champ.
	var g := Game.new(); g.set_seed("RICOCHEY"); g.start_game(1, 0.0)
	g.status = "playing"
	g.pierceT = 5.0
	var b: Variant = g.balls[0]
	b.stuck = false; b.x = 0.0; b.y = 0.0; b.z = g.playerZ + 10.0
	b.vx = 0.0; b.vy = 0.0; b.vz = 1500.0
	g.gates = []
	g.obstacles = [Level._obs({"z": g.playerZ + 600.0, "x": 0.0, "y": 0.0, "w": 300.0, "h": 300.0, "hp": 3})]
	g.magnets = []; g.powerups = []
	var walls_before := g.wallsBroken
	for _i in range(80):
		g._substep(C.FIXED_DT, InputState.new())
	if g.wallsBroken <= walls_before:
		_fail("pierce : obstacle non détruit alors que pierceT>0 (wallsBroken=%d)" % g.wallsBroken)
	elif not g.obstacles.is_empty():
		_fail("pierce : obstacle détruit mais encore présent dans le champ/rendu (count=%d)" % g.obstacles.size())
	else:
		print("  ✓ pierce : obstacle détruit en un passage et retiré du champ (wallsBroken %d→%d)" % [walls_before, g.wallsBroken])

func _brick_wall_breach() -> void:
	# Propriété ciblée : une BRIQUE (kind brick, hp=N) perd 1 HP par coup de bille, et CASSE à hp<=0.
	# Une bille dans l'axe d'une grosse brique centrale doit finir par la détruire en N passages max.
	var g := Game.new(); g.set_seed("RICOCHEY"); g.start_game(1, 0.0)
	g.status = "playing"; g.infiniteLives = true
	var cz := g.playerZ + 600.0
	g.gates = []   # pas de gate bloqueur : on isole la brique
	# Une seule grosse brique CENTRÉE (la bille tirée au centre tape dedans à coup sûr), HP=3.
	var brick := Level._obs({"z": cz, "x": 0.0, "y": 0.0, "w": 400.0, "h": 400.0,
		"hp": 3, "kind": "brick", "oshape": 0, "wallGroup": 1})
	g.obstacles = [brick]; g.magnets = []; g.powerups = []
	var b: Variant = g.balls[0]
	b.stuck = false; b.x = 0.0; b.y = 0.0; b.z = g.playerZ + 10.0
	b.vx = 0.0; b.vy = 0.0; b.vz = 1500.0
	var hp0 := int(brick["hp"])
	var walls_before := g.wallsBroken
	for _i in range(4000):
		g._substep(C.FIXED_DT, InputState.new())
	if g.wallsBroken <= walls_before:
		_fail("brick : brique non cassée après 4000 ticks (wallsBroken=%d, hp0=%d)" % [g.wallsBroken, hp0])
	elif not g.obstacles.is_empty():
		_fail("brick : brique cassée mais encore présente dans le champ/rendu (count=%d)" % g.obstacles.size())
	else:
		print("  ✓ brick : brique HP=%d détruite et retirée du champ (wallsBroken %d→%d)" % [hp0, walls_before, g.wallsBroken])

func _brick_wall_marker_no_cap() -> void:
	# Le gate brickWall est seulement un marqueur logique derrière les briques. S'il cape le scrolling,
	# il se comporte comme une porte 2x2 invisible et peut bloquer le joueur au stage 5.
	var g := Game.new(); g.set_seed("RICOCHEY"); g.start_game(1, 0.0)
	g.status = "playing"
	g.playerZ = 0.0
	g.gates = [Level._gate({"z": 300.0, "holeX": 0.0, "holeY": 0.0, "holeW": 2.0, "holeH": 2.0, "opaque": true, "brickWall": 1})]
	g.obstacles = []; g.magnets = []; g.powerups = []
	var inp := InputState.new()
	inp.throttle = 1.0
	for _i in range(100):
		g._substep(C.FIXED_DT, inp)
	if g.playerZ <= 300.0:
		_fail("brickWall marker : cap invisible détecté (playerZ=%.1f, gate=300)" % g.playerZ)
	else:
		print("  ✓ brickWall marker : ne cape pas le scrolling (playerZ=%.0f > gate=300)" % g.playerZ)

func _gate_iris_opens() -> void:
	# gate iris : son ouverture VARIE dans le temps (gate_gap doit montrer hw/hh changeants).
	var g := Game.new(); g.set_seed("RICOCHEY"); g.start_game(1, 0.0)
	var gate := Level._gate({"z": 1000.0, "holeX": 0.0, "holeY": 0.0, "holeW": 400.0, "holeH": 400.0,
		"kind": "iris", "axis": "x", "period": 3.0, "phase": 0.0, "amp": null})
	var min_hw := INF; var max_hw := -INF
	for k in range(240):   # 2 s à FIXED_DT
		var t := float(k) * C.FIXED_DT
		var gap := Level.gate_gap(gate, t)
		min_hw = minf(min_hw, float(gap["hw"]))
		max_hw = maxf(max_hw, float(gap["hw"]))
	if min_hw >= max_hw:
		_fail("gate iris : ouverture CONSTANTE (min=max=%.1f) — devrait varier" % min_hw)
	elif min_hw < 1.0:
		_fail("gate iris : ouverture se ferme totalement (hw<1) — injouable")
	else:
		print("  ✓ gate iris : ouverture varie (hw min=%.1f max=%.1f sur 2s)" % [min_hw, max_hw])

# ---------- C) Bornes hash_seed / stagecode ----------
func _hash_seed_bounds() -> void:
	# hash_seed : vide, 1 char, ASCII inchangé, pas de crash sur chaîne très longue.
	var h_empty := RNG.hash_seed("")
	var h_a := RNG.hash_seed("A")
	var h_long := RNG.hash_seed("X".repeat(10000))
	# bornes : vide = offset FNV initial ; pas d'overflow/crash sur long.
	if h_empty != 2166136261:
		_fail("hash_seed(\"\") = %d, attendu 2166136261 (offset FNV)" % h_empty)
	elif h_a != 3289118412:
		_fail("hash_seed(\"A\") = %d, attendu 3289118412" % h_a)
	elif h_long < 0 or h_long > 0xFFFFFFFF:
		_fail("hash_seed(long) hors bornes uint32 : %d" % h_long)
	else:
		print("  ✓ hash_seed : vide/A/long(10000) → uint32 valide (\"\"=%d, \"A\"=%d)" % [h_empty, h_a])

func _stagecode_bounds() -> void:
	# encode/decode roundtrip à l'index 0 et MAX ; rejet des invalides (longueur != 7, malformé).
	var seed := RNG.hash_seed("RICOCHEY")
	var code0 := StageCode.encode(seed, 0)
	var i0 := StageCode.decode(seed, code0)
	var code_max := StageCode.encode(seed, StageCode.MAX_STAGE_INDEX)
	var imax := StageCode.decode(seed, code_max)
	# invalides : longueur 6 et 8, et code bien formé mais faux.
	var bad_short := StageCode.decode(seed, "ABC123")
	var bad_long := StageCode.decode(seed, "ABCDEFGH")
	var bad_malformed := StageCode.decode(seed, "ZZZZZZZ")
	if i0 != 0:
		_fail("stagecode : decode(encode(0)) = %d, attendu 0" % i0)
	elif imax != StageCode.MAX_STAGE_INDEX:
		_fail("stagecode : decode(encode(MAX)) = %d, attendu %d" % [imax, StageCode.MAX_STAGE_INDEX])
	elif bad_short != -1 or bad_long != -1:
		_fail("stagecode : longueur != 7 non rejetée (6→%d, 8→%d)" % [bad_short, bad_long])
	elif bad_malformed != -1:
		_fail("stagecode : code malformé non rejeté (ZZZZZZZ → %d)" % bad_malformed)
	else:
		print("  ✓ stagecode : roundtrip 0/MAX OK + rejet longueur!=7 et malformé")

func _initialize() -> void:
	print("A) Reproductibilité (même seed+inputs → même état) :")
	_reproducibility()
	print("B) Collisions ciblées :")
	_gate_hole_passthrough()
	_gate_solid_rebound()
	_cleared_gate_still_collides()
	_gate_swept_xy_rebound()
	_obstacle_swept_xy_rebound()
	_obstacle_before_gate_same_tick()
	_pierce_destroys_obstacle()
	_brick_wall_breach()
	_brick_wall_marker_no_cap()
	_gate_iris_opens()
	print("C) Bornes hash_seed / stagecode :")
	_hash_seed_bounds()
	_stagecode_bounds()
	if _ok:
		print("✅ ROBUSTNESS GODOT OK (reproductibilité + collisions + bornes)")
	else:
		printerr("❌ ROBUSTNESS FAIL")
	quit(0 if _ok else 1)
