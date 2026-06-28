## Test HEADLESS : PADDLE ENNEMI (core/level.gd gen_enemy_paddles + core/game.gd _update_enemy).
## Vérifie : génération déterministe (RNG dérivé), activation, vitesse de poursuite BORNÉE,
## et RENVOI de la balle vers le joueur (vz repasse négatif).
## Lancer : Godot --headless --path . --script res://tests/test_enemy.gd
extends SceneTree

const Game := preload("res://core/game.gd")
const Level := preload("res://core/level.gd")
const C := preload("res://core/constants.gd")

var _ok := true
func _fail(m: String) -> void:
	_ok = false
	printerr("  ❌ " + m)

func _initialize() -> void:
	C.set_world_mode(true, 1.6)

	# A) DÉTERMINISME de la génération
	var seed := 4242
	var found_s := -1
	var mk := {}
	for s in range(8, 400):
		if Level.is_boss_stage(s):
			continue
		var arr: Array = Level.gen_enemy_paddles(s, seed)
		if arr.size() > 0:
			found_s = s
			mk = arr[0]
			break
	if found_s < 0:
		_fail("aucun marqueur ennemi généré sur 392 stages")
	else:
		var mk2: Dictionary = Level.gen_enemy_paddles(found_s, seed)[0]
		if int(mk2["id"]) != int(mk["id"]) or absf(float(mk2["z"]) - float(mk["z"])) > 0.001:
			_fail("génération ennemi NON déterministe")
		print("  • marqueur ennemi au stage %d (z=%.0f, maxSpeed=%.0f)" % [found_s + 1, float(mk["z"]), float(mk["maxSpeed"])])

	# B) IA : activation + vitesse bornée + renvoi
	var g := Game.new()
	g.set_seed("RICOCHEY")
	g.enableEnemyPaddle = true
	g.start_game(1, 0.0)
	var ez: float = g.playerZ + 800.0
	g.enemyMarkers = [{"z": ez, "halfW": 220.0, "halfH": 220.0, "maxSpeed": 400.0, "errorAmp": 0.0, "id": 123, "duration": 4.0, "used": false}]
	var b = g.balls[0]
	b.stuck = false
	b.x = 0.0; b.y = 0.0; b.z = g.playerZ + 100.0
	b.vx = 300.0; b.vy = 0.0; b.vz = 1500.0

	var activated := false
	var returned := false
	var bound: float = 400.0 * C.FIXED_DT * 1.05 + 0.01   # déplacement max/axe/substep
	for i in range(600):
		# intégration manuelle simple de la balle (sans rebond mur pour le test)
		b.prevZ = b.z
		b.z += b.vz * C.FIXED_DT
		b.x += b.vx * C.FIXED_DT
		b.y += b.vy * C.FIXED_DT
		g.time += C.FIXED_DT
		var ex0: float = g.enemy.x
		var ey0: float = g.enemy.y
		g._update_enemy(C.FIXED_DT)
		if g.enemyActive:
			activated = true
			if absf(g.enemy.x - ex0) > bound or absf(g.enemy.y - ey0) > bound:
				_fail("ennemi dépasse maxSpeed (Δ=%.2f > %.2f)" % [maxf(absf(g.enemy.x - ex0), absf(g.enemy.y - ey0)), bound])
				break
		if b.vz < 0:
			returned = true
			break
	if not activated:
		_fail("le paddle ennemi ne s'est jamais ACTIVÉ")
	if not returned:
		_fail("le paddle ennemi n'a pas RENVOYÉ la balle (vz resté > 0)")

	if _ok:
		print("✅ ENEMY GODOT OK (déterminisme + vitesse bornée + renvoi)")
	else:
		printerr("❌ ENEMY GODOT FAIL")
	quit(0 if _ok else 1)
