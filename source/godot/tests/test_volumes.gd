## COLLISION DES VOLUMES ÉDITEUR (cube profond `d`, mur épais `thick`) : la balle rebondit sur la
## BONNE face (avant/arrière) et ne peut pas entrer LATÉRALEMENT dans un volume. Régression du bug
## « la boule traverse des murs » (collision plan vs rendu volume).
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const InputState := preload("res://core/input_state.gd")

var ok := true

func _fail(m: String) -> void:
	ok = false
	printerr("  ❌ " + m)

func _mk(pack: Dictionary) -> Game:
	var g := Game.new()
	g.set_seed("VOLTEST")
	g.start_game(1, 0.0)
	g.set_editor_pack(EditorLevel.normalize_pack(pack))
	g.editor_rebuild()
	g.lives = 99
	g.status = "playing"   # sinon "ready" recolle la balle à la raquette à chaque step
	return g

func _run(g: Game, steps: int) -> void:
	var inp := InputState.new()
	for _i in range(steps):
		g.step(C.FIXED_DT, inp)

func _initialize() -> void:
	# --- 1. CUBE PROFOND : la balle DERRIÈRE qui revient rebondit sur la face ARRIÈRE (oz+d), pas dedans ---
	var g1 := _mk({"levels": [{"obstacles": [{"id": "o", "z": 2000.0, "x": 0.0, "y": 0.0, "w": 400.0, "h": 400.0, "d": 500.0}]}]})
	var b1 = g1.balls[0]
	b1.stuck = false
	b1.x = 0.0; b1.y = 0.0; b1.z = 2900.0
	b1.vx = 0.0; b1.vy = 0.0; b1.vz = -2000.0
	_run(g1, 60)
	if b1.z < 2500.0 - 1.0:
		_fail("cube profond: rebond ARRIÈRE attendu à z>=2500 (face oz+d), balle à z=%.1f (dans/à travers le volume)" % b1.z)

	# --- 2. CUBE PROFOND : entrée LATÉRALE interdite (balle dans la tranche de profondeur, glisse en X) ---
	var g2 := _mk({"levels": [{"obstacles": [{"id": "o", "z": 2000.0, "x": 0.0, "y": 0.0, "w": 300.0, "h": 900.0, "d": 600.0}]}]})
	var b2 = g2.balls[0]
	b2.stuck = false
	b2.x = -330.0; b2.y = 0.0; b2.z = 2300.0   # dans la tranche [2000,2600], à gauche du cube
	b2.vx = 1200.0; b2.vy = 0.0; b2.vz = 0.0
	_run(g2, 40)
	if absf(b2.x) < 150.0 + C.BALL_R - 2.0 and b2.z > 2000.0 and b2.z < 2600.0:
		_fail("cube profond: la balle est ENTRÉE latéralement dans le volume (x=%.1f z=%.1f)" % [b2.x, b2.z])

	# --- 3. MUR ÉPAIS : la balle DERRIÈRE qui revient (hors ouverture) rebondit sur la face ARRIÈRE ---
	var g3 := _mk({"levels": [{"gates": [{"id": "g", "z": 2000.0, "thick": 500.0, "holes": [{"x": -260.0, "y": -380.0, "w": 120.0, "h": 120.0}]}]}]})
	var b3 = g3.balls[0]
	b3.stuck = false
	b3.x = 200.0; b3.y = 200.0; b3.z = 2900.0   # loin de l'ouverture
	b3.vx = 0.0; b3.vy = 0.0; b3.vz = -2000.0
	_run(g3, 60)
	if b3.z < 2500.0 - 1.0:
		_fail("mur épais: rebond ARRIÈRE attendu à z>=2500 (face gz+thick), balle à z=%.1f" % b3.z)

	# --- 4. TUNNEL : dans l'épaisseur d'une ouverture, la balle reste DANS l'ouverture (parois du tunnel) ---
	var g4 := _mk({"levels": [{"gates": [{"id": "g", "z": 2000.0, "thick": 600.0, "holes": [{"x": 0.0, "y": 0.0, "w": 300.0, "h": 300.0}]}]}]})
	var b4 = g4.balls[0]
	b4.stuck = false
	b4.x = 0.0; b4.y = 0.0; b4.z = 2300.0   # au milieu du tunnel
	b4.vx = 1500.0; b4.vy = 0.0; b4.vz = 0.0
	_run(g4, 40)
	if b4.z > 2000.0 and b4.z < 2600.0 and absf(b4.x) > 150.0 - C.BALL_R + 12.0:
		_fail("tunnel: la balle a QUITTÉ l'ouverture latéralement (x=%.1f, borne %.1f)" % [b4.x, 150.0 - C.BALL_R])

	# --- 5. GOLDEN-SAFE : obstacle SANS d (procédural) → plan simple, rebond avant identique ---
	var g5 := _mk({"levels": [{"obstacles": [{"id": "o", "z": 2000.0, "x": 0.0, "y": 0.0, "w": 400.0, "h": 400.0}]}]})
	var b5 = g5.balls[0]
	b5.stuck = false
	b5.x = 0.0; b5.y = 0.0; b5.z = 1500.0
	b5.vx = 0.0; b5.vy = 0.0; b5.vz = 2000.0
	_run(g5, 60)
	if b5.z > 2000.0 + 1.0:
		_fail("plan simple: la balle aurait dû rebondir sur la face avant z=2000 (z=%.1f)" % b5.z)

	print("✅ VOLUMES OK" if ok else "❌ VOLUMES FAIL")
	quit(0 if ok else 1)
