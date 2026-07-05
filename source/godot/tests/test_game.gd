## Test HEADLESS structurel du cœur de simulation (ball/paddle/game/demo_bot).
## Pas de bit-exact sur longue durée (sin/cos/hypot divergent légèrement entre runtimes → chaos des
## rebonds) : on vérifie des PROPRIÉTÉS, comme les garde-fous TS.
##   A) bot-progress : l'IA partagée traverse ≥ 8 stages, balles TOUJOURS bornées, pas de crash.
##   B) no-coast     : un joueur PASSIF (raquette centrée, lance tout droit) fait game-over ≤ stage 7.
## Lancer : ~/bin/godot --headless --path . --script res://tests/test_game.gd
extends SceneTree

const Game := preload("res://core/game.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const InputState := preload("res://core/input_state.gd")
const C := preload("res://core/constants.gd")

var _ok := true

func _fail(msg: String) -> void:
	_ok = false
	printerr("  ❌ " + msg)

## Vérifie qu'aucune balle libre n'a quitté la section du tunnel (escape-probe).
func _check_bounds(g: Game, ctx: String) -> bool:
	var lim_x := C.HALF_W + C.BALL_R + 2.0
	var lim_y := C.HALF_H + C.BALL_R + 2.0
	for b in g.balls:
		if abs(b.x) > lim_x or abs(b.y) > lim_y:
			_fail("%s : balle hors-bornes x=%.1f y=%.1f (lim %.0f/%.0f)" % [ctx, b.x, b.y, lim_x, lim_y])
			return false
	if g.balls.size() > 8:
		_fail("%s : trop de balles (%d)" % [ctx, g.balls.size()])
		return false
	return true

# ---------- A) bot-progress ----------
func _bot_progress(seed_text: String, target: int) -> void:
	var g := Game.new()
	g.set_seed(seed_text)
	g.infiniteLives = true        # bot-to-100 : on prouve la NAVIGATION, pas la survie
	g.start_game(1, 0.0)
	var inp := InputState.new()
	var max_steps := 200000
	var reached := 1
	var old_human := DemoBot.human_speed
	var old_avoid := DemoBot.avoid_obstacles
	var old_speed := DemoBot.PAD_HUMAN_SPEED
	DemoBot.human_speed = true
	DemoBot.avoid_obstacles = true
	DemoBot.PAD_HUMAN_SPEED = 2600.0
	for i in range(max_steps):
		DemoBot.demo_input(g, inp)
		g.step(C.FIXED_DT, inp)
		if not _check_bounds(g, "bot[%s]@step%d" % [seed_text, i]):
			DemoBot.human_speed = old_human
			DemoBot.avoid_obstacles = old_avoid
			DemoBot.PAD_HUMAN_SPEED = old_speed
			return
		reached = g.stage()
		if reached >= target:
			break
	DemoBot.human_speed = old_human
	DemoBot.avoid_obstacles = old_avoid
	DemoBot.PAD_HUMAN_SPEED = old_speed
	if reached < target:
		_fail("bot[%s] bloqué au stage %d (cible %d) — l'IA n'avance pas" % [seed_text, reached, target])
	else:
		print("  ✓ bot[%s] atteint le stage %d (score %d, %d balle(s))" % [seed_text, reached, g.score, g.balls.size()])

# ---------- B) no-coast ----------
func _no_coast(seed_text: String) -> void:
	var g := Game.new()
	g.set_seed(seed_text)
	g.infiniteLives = false
	g.start_game(1, 0.0)
	var inp := InputState.new()
	var max_steps := 200000
	var coasted := false
	for i in range(max_steps):
		# joueur PASSIF : raquette centrée, pousse tout droit, relance dès que prêt.
		inp.paddleX = 0.0
		inp.paddleY = 0.0
		inp.throttle = 1.0
		inp.launch = g.status == "ready"
		g.step(C.FIXED_DT, inp)
		if g.status == "gameover":
			break
		if g.stage() > 7 and g.lives > 0 and g.status == "playing":
			coasted = true
			break
	if coasted:
		_fail("no-coast[%s] : joueur passif a COASTÉ au-delà du stage 7 (stage %d, %d vies)" % [seed_text, g.stage(), g.lives])
	elif g.status != "gameover":
		_fail("no-coast[%s] : ni game-over ni coast en %d steps (stage %d) — état indéterminé" % [seed_text, max_steps, g.stage()])
	else:
		print("  ✓ no-coast[%s] : game-over au stage %d (≤ 7) — il FAUT viser" % [seed_text, g.stage()])

# ---------- C) 2 joueurs : snapshot complet, pas de fuite d'état ----------
func _two_player() -> void:
	var g := Game.new()
	g.set_seed("RICOCHEY")
	g.start_game(2, 0.0)
	# C.1 structurel : _fresh_run / _capture DOIVENT exposer EXACTEMENT les mêmes clés
	# (un mismatch crashe _restore au switch de joueur, sans filet).
	var kf: Array = g._fresh_run(0.0).keys(); kf.sort()
	var kc: Array = g._capture().keys(); kc.sort()
	if kf != kc:
		_fail("2P : clés _fresh_run != _capture (mismatch -> crash au switch)")
		return
	# C.2 anti-fuite : on salit les transients du joueur 0, on force un switch, le joueur 1
	# NE DOIT PAS en hériter (ils doivent revenir aux valeurs fraîches de son snapshot).
	g._bossStuckT = 5.0; g._blockT = 3.0; g._electricCd = 0.4
	g._brickStuckT = 2.0; g.hitStopT = 0.05; g.lastLoot = "x2"; g.lootSeq = 7
	# + champs 1.E : lastPowerKind (cosmétique), paddle ennemi (dormant), enemyMarkers/_fieldTick (partagés avant).
	g.lastPowerKind = "bigger"
	g.enemyActive = true; g.enemyZ = 1234.0; g.enemyTtl = 5.0; g.enemyMaxSpeed = 400.0; g.enemyId = 99
	g.enemyMarkers = [{"z": 999.0, "used": true}]
	g._fieldTick = 42
	g._lose_life()  # capture J0 (avec les transients), bascule sur J1
	if g.active != 1:
		_fail("2P : le switch de joueur n'a pas eu lieu (active=%d)" % g.active)
		return
	var leaked := g._bossStuckT != 0.0 or g._blockT != 0.0 or g._electricCd != 0.0 \
		or g._brickStuckT != 0.0 or g.hitStopT != 0.0 or g.lastLoot != null or g.lootSeq != 0 \
		or g.lastPowerKind != "" or g.enemyActive or g.enemyZ != 0.0 or g.enemyId != 0 \
		or g.enemyMarkers.size() != 0 or g._fieldTick == 42   # fieldTick repart de 0 (puis ensure_field → 1), pas hérité de J0
	if leaked:
		_fail("2P : FUITE d'état J0->J1 (bossStuckT=%.1f lastPowerKind=%s enemyActive=%s fieldTick=%d)" % [g._bossStuckT, g.lastPowerKind, g.enemyActive, g._fieldTick])
		return
	# le snapshot du joueur 0 a bien CAPTURÉ ses transients
	if float(g._snaps[0]["bossStuckT"]) != 5.0 or int(g._snaps[0]["lootSeq"]) != 7 \
		or String(g._snaps[0]["lastPowerKind"]) != "bigger" or g._snaps[0]["enemyMarkers"].size() != 1:
		_fail("2P : snapshot J0 n'a pas capturé les transients (bossStuckT/lootSeq/lastPowerKind/enemyMarkers)")
		return
	print("  ✓ 2P : snapshot complet (clés alignées) + aucune fuite J0→J1 (incl. enemy/paddle ennemi/lastPowerKind)")

# ---------- D) campagne finie (WIN) vs endless ----------
func _win_finite() -> void:
	# Campagne finie : franchir FINAL_STAGE -> status "win".
	var g := Game.new()
	g.set_seed("RICOCHEY")
	g.infiniteLives = true
	g.start_game(1, float(Game.FINAL_STAGE - 1) * C.STAGE_SPAN)
	g.status = "playing"
	g.playerZ = float(Game.FINAL_STAGE) * C.STAGE_SPAN + 50.0  # juste après le dernier stage
	g._prevStage = Game.FINAL_STAGE
	var inp := InputState.new()
	inp.throttle = 0.0
	g._substep(C.FIXED_DT, inp)
	if g.status != "win":
		_fail("campagne finie : pas de 'win' au stage %d (status=%s, stage=%d)" % [Game.FINAL_STAGE, g.status, g.stage()])
	else:
		print("  ✓ campagne finie : VICTOIRE au franchissement du stage %d" % Game.FINAL_STAGE)
	# Mode endless : PAS de win.
	var g2 := Game.new()
	g2.set_seed("RICOCHEY")
	g2.infiniteLives = true
	g2.endless = true
	g2.start_game(1, float(Game.FINAL_STAGE - 1) * C.STAGE_SPAN)
	g2.status = "playing"
	g2.playerZ = float(Game.FINAL_STAGE) * C.STAGE_SPAN + 50.0
	g2._prevStage = Game.FINAL_STAGE
	g2._substep(C.FIXED_DT, InputState.new())
	if g2.status == "win":
		_fail("mode endless : ne devrait PAS déclencher 'win'")
	else:
		print("  ✓ mode endless : continue au-delà du stage %d (pas de win)" % Game.FINAL_STAGE)

func _initialize() -> void:
	print("A) bot-progress (navigation IA + bornage) :")
	_bot_progress("RICOCHEY", 8)
	_bot_progress("AMIGA1985", 8)
	print("B) no-coast (anti-farm) :")
	_no_coast("RICOCHEY")
	print("C) 2 joueurs (snapshot + anti-fuite) :")
	_two_player()
	print("D) campagne finie / endless :")
	_win_finite()
	if _ok:
		print("✅ GAME GODOT OK (bot-progress + no-coast + 2P snapshot)")
	else:
		printerr("❌ GAME GUARDRAILS FAIL")
	quit(0 if _ok else 1)
