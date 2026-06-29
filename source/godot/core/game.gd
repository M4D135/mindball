## Game.gd — port de src/core/game.ts. Simulation pure (sans rendu/son). TUNNEL CONTINU INFINI :
## sections générées en streaming devant, purgées derrière. Passer un stage = un COMPTEUR (pas de
## reset de position). Le core n'émet que des événements (Array `events`).
##
## Vérifié par garde-fous STRUCTURELS (cf tests/test_game.gd) : pas de bit-exact sur longue durée
## (sin/cos/hypot divergent légèrement entre runtimes → chaos des rebonds), on teste des PROPRIÉTÉS
## (jouabilité, anti-coast, bornage) comme les garde-fous TS.
class_name Game
extends RefCounted

const C := preload("res://core/constants.gd")
const RNG := preload("res://core/rng.gd")
const Level := preload("res://core/level.gd")
const Ball := preload("res://core/ball.gd")
const Paddle := preload("res://core/paddle.gd")
const DemoBot := preload("res://core/demo_bot.gd")  # réutilisé par l'IA du paddle ennemi (_fold)
const WorldConfig := preload("res://core/world_config.gd")

const STUCK_DEATH_S := 9.0   # coince trop longtemps a un mur (balle qui ne franchit jamais) -> perte de vie (anti-boucle, pas de skip)
const PADDLE_MIN := 45.0
const PADDLE_MAX_W := 340.0
const PADDLE_MAX_H := 270.0
const DEF_HW := C.PADDLE_W / 2.0
const DEF_HH := C.PADDLE_H / 2.0
const MAX_BALLS := 6
const TWIN_TIME := 14.0
const CULL_BEHIND := 500.0
const COLLIDE_BROAD := C.MAX_VZ * C.FIXED_DT + 2.0 * C.BALL_R + 8.0
const GLUE_HOLD_S := 2.0
const FINAL_STAGE := 50  # campagne finie : franchir le stage 50 = VICTOIRE ("Ultimate Light"), sauf mode endless

# --- état joueur courant ---
var balls: Array = []
var paddle: Paddle = Paddle.new()
var twin: Paddle = Paddle.new()
## Dimensions physiques FIGÉES du tunnel pour cette run (découple le cœur des globaux C.HALF_W/H).
## Fixée à start_game/rebuild_field ; jamais mutée pendant la simulation.
var world: WorldConfig = WorldConfig.portrait()
var twinActive := false
var twinTtl := 0.0
var status := "intro"
var introT := 0.0
var stageBannerT := 0.0
var playerZ := 0.0
var lives := C.START_LIVES
var score := 0
var stageTime := float(C.STAGE_TIME)
var volleys := 0
var wallsBroken := 0
var combo := 0
var comboTimer := 0.0
var time := 0.0
var glue := false
var glueTtl := 0.0
var pierceT := 0.0
var shieldOn := false
var scoreMulT := 0.0
var fastT := 0.0
var fogT := 0.0
var lastLoot = null
var lootSeq := 0
var boostFx := false
var hitStopT := 0.0 # HIT-STOP (Nintendo) : gel d'image restant après un gros impact — lu par le rendu
var infiniteLives := false
var enableMultiWalls := false  # backlog: murs MULTI-CARTES (gén. via RNG dérivé → golden intact)
var enableEnemyPaddle := false # backlog: PADDLE ENNEMI (raquette adverse temporaire)
var endless := false           # false = campagne finie (→ "win" au stage FINAL_STAGE) ; true = arcade infini
var enemyMarkers: Array = []   # marqueurs générés (RNG dérivé), comme le champ
var enemy: Paddle = Paddle.new()
var enemyActive := false
var enemyZ := 0.0
var enemyTtl := 0.0
var enemyMaxSpeed := 0.0
var enemyErrorAmp := 0.0
var enemyId := 0
var difficulty := 1
var continues := 3
var _electricCd := 0.0
var _blockWallZ := -1.0
var _blockT := 0.0
var _bossStuckT := 0.0
var _brickStuckT := 0.0
var glueHoldT := 0.0
var _pendingLaunch := false
var timeoutCount := 0
var events: Array = []
var seedText := "RICOCHEY"
var seedNum := RNG.hash_seed("RICOCHEY")
var numPlayers := 1
var active := 0
# champ continu (z absolu)
var gates: Array = []
var obstacles: Array = []
var powerups: Array = []
var magnets: Array = []
var lastPowerKind := ""   # dernier power-up ramassé → couleur du cadre raquette (rendu)
var _genTo := 0
var _prevStage := 1
var _fieldTick := 0
var _snaps: Array = []
var _acc := 0.0
var _scoreF := 0.0
var _ticks := 0   # compteurs de TICKS (déterminisme) : time = _ticks * FIXED_DT (calculé, pas accumulé)
var _introTicks := 0   # intro en ticks (= introT en secondes / FIXED_DT)
var _hitStopTicks := 0  # hit-stop en ticks restants (gel exact, indépendant du framerate)
const INTRO_TICKS := 240   # 2.0 s à FIXED_DT (introT >= 2.0 → _introTicks >= 240)
const MAX_HITSTOP_TICKS := 10   # ~0.083 s (garde-fou : un hit-stop ne dépasse jamais ~10 ticks)
const MAX_SUBSTEPS := 8   # anti spiral-of-death : plafond de substeps/frame (au-delà, on droppe le reliquat)

func _init() -> void:
	balls = [Ball.new()]
	balls[0].reset_on_paddle(0, 0, 0)
	_assign_world(paddle)
	_assign_world(twin)
	_assign_world(enemy)

## Relie un paddle au WorldConfig de cette run (collision/eff_hw/set_from_normalized lisent world).
func _assign_world(p: Paddle) -> void:
	p.world = world

## Ajuste les dimensions physiques d'une run quand le rendu choisit un tunnel plus étroit/large.
## Les tests headless gardent le monde portrait canonique ; le runtime 3D iPhone l'appelle avant start_game.
func set_world_size(half_w: float, half_h: float) -> void:
	world = WorldConfig.new(half_w, half_h)
	_assign_world(paddle)
	_assign_world(twin)
	_assign_world(enemy)
	var bhw := _base_paddle_hw()
	var bhh := _base_paddle_hh()
	paddle.halfW = bhw; paddle.halfH = bhh
	twin.halfW = bhw; twin.halfH = bhh

func _base_paddle_hw() -> float:
	var sx := clampf(world.HALF_W / float(C.HALF_W_PORTRAIT), 0.55, 1.0)
	return clampf(DEF_HW * sx, PADDLE_MIN, minf(PADDLE_MAX_W, world.HALF_W * 0.72))

func _base_paddle_hh() -> float:
	var sy := clampf(world.HALF_H / float(C.HALF_H_PORTRAIT), 0.55, 1.0)
	return clampf(DEF_HH * sy, PADDLE_MIN, minf(PADDLE_MAX_H, world.HALF_H * 0.65))

func set_seed(text: String) -> void:
	seedText = text
	# hash_seed n'est bit-exact vs JS qu'en ASCII (unicode_at code-point vs charCodeAt UTF-16) :
	# un seed accentué/emoji divergerait entre runtimes ET invaliderait les codes de stage partagés.
	# On NE change PAS le hash (compat) — on avertit seulement.
	for i in text.length():
		if text.unicode_at(i) > 127:
			push_warning("RICOCHEY: seed non-ASCII '%s' — déterminisme cross-runtime non garanti." % text)
			break
	seedNum = RNG.hash_seed(text)

# --- accesseurs (étaient des getters TS) ---
func stage() -> int:
	return floori(playerZ / C.STAGE_SPAN) + 1
func level_number() -> int:
	return stage()
func theme_index() -> int:
	var n: int = C.THEMES.size()
	return ((stage() - 1) % n + n) % n
func is_challenge() -> bool:
	return Level.is_challenge_stage(stage() - 1)
func light_mode() -> String:
	# Un PASSAGE thémé impose son ambiance lumineuse ; sinon ambiance déterministe normale.
	var pt = passage_theme()
	if pt != null:
		if pt == "disco": return "disco"
		if pt == "storm": return "strobe"
		if pt == "void": return "dark"
		if pt == "inferno": return "pulse"
		return "normal"
	return Level.stage_light(stage() - 1, seedNum)
## Niveau MORPH : index de forme imposé ce niveau (1=rond 2=losange 3=triangle 5=hexa) ou -1.
func shape_morph() -> int:
	return Level.morph_shape_of(stage())
## Passage THÉMÉ de ce niveau (disco/ice/casino/inferno/storm/void) ou null.
func passage_theme():
	return Level.passage_theme_of(stage())
func progress() -> float:
	return fmod(playerZ, C.STAGE_SPAN) / C.STAGE_SPAN
func stage_code() -> String:
	return _code_for(stage() - 1)

func _code_for(i: int) -> String:
	var SC = load("res://core/stagecode.gd")
	if SC == null:
		return ""
	return SC.encode(seedNum, i)

## Démarre au stage dont le code correspond (saut z absolu).
func start_at_code(code: String) -> bool:
	var SC = load("res://core/stagecode.gd")
	if SC == null:
		return false
	var i: int = SC.decode(seedNum, code)
	if i < 0:
		return false
	start_game(numPlayers, i * C.STAGE_SPAN)
	return true

func _sp(b) -> float:
	return sqrt(b.vx * b.vx + b.vy * b.vy + b.vz * b.vz)

## HIT-STOP : fige le jeu quelques ms (max 80) après un gros impact → punch « Nintendo ». Le gel
## suspend TOUT (sim + timer) ; seul hitStopTicks décompte (en ticks EXACTS, indépendant du framerate).
## hitStopT reste exposé au rendu (FOV punch) = reconverti depuis _hitStopTicks à chaque tick.
func _punch(s: float) -> void:
	var ticks: int = mini(MAX_HITSTOP_TICKS, int(ceil(s / C.FIXED_DT)))
	_hitStopTicks = maxi(_hitStopTicks, ticks)
	hitStopT = float(_hitStopTicks) * C.FIXED_DT

## Plafond de vitesse de balle piloté par le stage : la balle accélère avec les niveaux, pas juste parce
## qu'elle rebondit souvent. Le plafond global reste une sécurité technique/collision.
func _ball_speed_cap(stage_num := -1) -> float:
	var s := stage() if stage_num <= 0 else stage_num
	var cap: float
	if s <= 3:
		cap = 1400.0 + float(s - 1) * 80.0
	elif s <= 8:
		cap = 1620.0 + float(s - 3) * 95.0
	elif s <= 20:
		cap = 2100.0 + float(s - 8) * 55.0
	else:
		cap = 2760.0 + float(s - 20) * 25.0
	var spdMode := 0.90 if difficulty == 0 else (1.08 if difficulty == 2 else 1.0)
	return clampf(cap * spdMode, C.INITIAL_VZ * 0.75, C.MAX_VZ)

func _cap_ball_speed(vz: float) -> float:
	var sgn := signf(vz)
	if sgn == 0.0:
		return 0.0
	return sgn * minf(absf(vz), _ball_speed_cap())

## RETOUR DE PROXIMITÉ : un rebond sur un mur juste DEVANT le joueur renvoie la balle plus vite
## (fidélité Light Corridor), mais seulement jusqu'au plafond du stage courant.
func _prox_return(speed: float, wallZ: float) -> float:
	var cap := _ball_speed_cap()
	var ahead := wallZ - playerZ
	if ahead <= 0:
		return minf(cap, speed)
	var prox := maxf(0.0, 1.0 - ahead / C.PROX_REACT)
	return minf(cap, speed * (1.0 + C.PROX_RETURN * prox))

func _emit(type: String, depth := 0.0, speed := 0.0, x := 0.0, y := 0.0, points := 0, mat := 0) -> void:
	events.append({"type": type, "depth": depth, "speed": speed, "x": x, "y": y, "points": points, "mat": mat})

func _find_first(arr: Array, pred: Callable) -> Variant:
	for e in arr:
		if pred.call(e):
			return e
	return null

# --- champ continu : génère devant, purge derrière ---
func ensure_field() -> void:
	var horizon := playerZ + C.DRAW_DISTANCE + C.STAGE_SPAN
	while _genTo * C.STAGE_SPAN < horizon:
		var c := Level.gen_chunk(_genTo, seedNum, world.dims())
		gates.append_array(c["gates"])
		if enableMultiWalls:
			# Mur multi : ajoute SAUF s'il est colle a un mur de briques / boss (balle piegee ENTRE les
			# deux plans = COINCE injuste). Dans ce cas on le laisse tomber (le mur multi est optionnel).
			for mw in Level.gen_multi_gates(_genTo, seedNum, world.dims()):
				var tooClose := false
				for o in c["obstacles"]:
					if (o.get("kind") == "brick" or o.get("boss") != null) and absf(float(o["z"]) - float(mw["z"])) < 900.0:
						tooClose = true
						break
				if not tooClose:
					gates.append(mw)
		if enableEnemyPaddle:
			enemyMarkers.append_array(Level.gen_enemy_paddles(_genTo, seedNum, world.dims()))
		obstacles.append_array(c["obstacles"])
		powerups.append_array(c["powerups"])
		magnets.append_array(c["magnets"])
		_genTo += 1
	var back := playerZ - CULL_BEHIND
	if gates.size() and gates[0]["z"] < back:
		gates = gates.filter(func(g): return g["z"] >= back)
	_fieldTick += 1
	if _fieldTick % 20 == 0:
		obstacles = obstacles.filter(func(o): return o["z"] >= back)
		powerups = powerups.filter(func(p): return p["z"] >= back and not p.get("taken"))
		magnets = magnets.filter(func(m): return m["z"] + m["zr"] >= back)
		enemyMarkers = enemyMarkers.filter(func(m): return m["z"] >= back)

## Régénère le champ avec les dimensions de monde COURANTES (changement d'orientation).
func rebuild_field() -> void:
	var z0 := floori(playerZ / C.STAGE_SPAN) * C.STAGE_SPAN
	gates = gates.filter(func(g): return g["z"] < z0)
	obstacles = obstacles.filter(func(o): return o["z"] < z0)
	powerups = powerups.filter(func(p): return p["z"] < z0)
	magnets = magnets.filter(func(m): return m["z"] < z0)
	_genTo = floori(z0 / C.STAGE_SPAN)
	ensure_field()
	if status == "playing" or status == "ready":
		for b in balls:
			b.reset_on_paddle(0, 0, playerZ)
		status = "ready"

func start_game(n := 1, startZ := 0.0) -> void:
	numPlayers = int(clampi(n, 1, 2))
	active = 0
	time = 0.0
	_ticks = 0          # temps reproductible : _ticks repart de 0 à chaque run
	_introTicks = 0
	_hitStopTicks = 0
	hitStopT = 0.0
	_acc = 0.0
	_snaps = []
	for p in range(numPlayers):
		_snaps.append(_fresh_run(startZ))
	_restore(_snaps[0])
	continues = 3
	status = "ready"
	stageBannerT = 2.6

## CONTINUE : reprend au stage courant avec vies pleines. False si plus de continue.
func continue_run() -> bool:
	if continues <= 0 or numPlayers != 1:
		return false
	continues -= 1
	lives = C.START_LIVES
	combo = 0
	comboTimer = 0.0
	_serve_ready()
	return true

func scores() -> Array:
	var out: Array = []
	for p in range(numPlayers):
		out.append(score if p == active else _snaps[p]["score"])
	return out

func lives_arr() -> Array:
	var out: Array = []
	for p in range(numPlayers):
		out.append(lives if p == active else _snaps[p]["lives"])
	return out

func _fresh_run(startZ: float) -> Dictionary:
	var b = Ball.new()
	b.reset_on_paddle(0, 0, startZ)
	return {
		"lives": C.START_LIVES, "score": 0, "scoreF": 0.0, "playerZ": startZ,
		"stageTime": C.stage_time_budget(floori(startZ / C.STAGE_SPAN) + 1),
		"balls": [b], "glue": false, "glueTtl": 0.0, "volleys": 0, "wallsBroken": 0, "combo": 0, "comboTimer": 0.0,
		"twinActive": false, "twinTtl": 0.0, "twinX": 0.0, "twinY": 0.0, "twinHW": _base_paddle_hw(), "twinHH": _base_paddle_hh(),
		"paddleHW": _base_paddle_hw(), "paddleHH": _base_paddle_hh(),
		"gates": [], "obstacles": [], "powerups": [], "magnets": [],
		"enemyMarkers": [], "fieldTick": 0,
		"genTo": int(max(0, floori((startZ - CULL_BEHIND) / C.STAGE_SPAN))),
		"prevStage": floori(startZ / C.STAGE_SPAN) + 1,
		"timeoutCount": 0,
		"pierceT": 0.0, "shieldOn": false, "scoreMulT": 0.0, "fastT": 0.0, "fogT": 0.0,
		"time": 0.0, "stageBannerT": 0.0,
		"ticks": 0, "hitStopTicks": 0,
		"lastPowerKind": "",
		# transients par-run (sinon fuite d'un joueur à l'autre en 2P) — clés alignées capture/restore.
		"electricCd": 0.0, "blockWallZ": -1.0, "blockT": 0.0, "bossStuckT": 0.0, "brickStuckT": 0.0,
		"hitStopT": 0.0, "lastLoot": null, "lootSeq": 0,
	}

func _capture() -> Dictionary:
	return {
		"lives": lives, "score": score, "scoreF": _scoreF, "playerZ": playerZ,
		"stageTime": stageTime, "balls": balls, "glue": glue, "glueTtl": glueTtl, "volleys": volleys,
		"wallsBroken": wallsBroken, "combo": combo, "comboTimer": comboTimer, "twinActive": twinActive, "twinTtl": twinTtl,
		"twinX": twin.x, "twinY": twin.y, "twinHW": twin.halfW, "twinHH": twin.halfH,
		"paddleHW": paddle.halfW, "paddleHH": paddle.halfH,
		"gates": gates, "obstacles": obstacles, "powerups": powerups, "magnets": magnets,
		"enemyMarkers": enemyMarkers.duplicate(), "fieldTick": _fieldTick,
		"genTo": _genTo, "prevStage": _prevStage,
		"timeoutCount": timeoutCount,
		"pierceT": pierceT, "shieldOn": shieldOn, "scoreMulT": scoreMulT, "fastT": fastT, "fogT": fogT,
		"time": time, "stageBannerT": stageBannerT,
		"ticks": _ticks, "hitStopTicks": _hitStopTicks,
		"lastPowerKind": lastPowerKind,
		"electricCd": _electricCd, "blockWallZ": _blockWallZ, "blockT": _blockT, "bossStuckT": _bossStuckT, "brickStuckT": _brickStuckT,
		"hitStopT": hitStopT, "lastLoot": lastLoot, "lootSeq": lootSeq,
	}

func _restore(s: Dictionary) -> void:
	lives = s["lives"]; score = s["score"]; _scoreF = s["scoreF"]; playerZ = s["playerZ"]
	stageTime = s["stageTime"]; balls = s["balls"]; glue = s["glue"]; glueTtl = s["glueTtl"]; volleys = s["volleys"]
	wallsBroken = s["wallsBroken"]; combo = s["combo"]; comboTimer = s["comboTimer"]; twinActive = s["twinActive"]; twinTtl = s["twinTtl"]
	twin.x = s["twinX"]; twin.y = s["twinY"]; twin.halfW = s["twinHW"]; twin.halfH = s["twinHH"]
	paddle.halfW = s["paddleHW"]; paddle.halfH = s["paddleHH"]
	gates = s["gates"]; obstacles = s["obstacles"]; powerups = s["powerups"]; magnets = s["magnets"]
	enemyMarkers = s["enemyMarkers"].duplicate()   # copie propre (sinon aliasing entre joueurs)
	_fieldTick = int(s["fieldTick"])
	_genTo = s["genTo"]; _prevStage = s["prevStage"]
	timeoutCount = s["timeoutCount"]
	pierceT = s["pierceT"]; shieldOn = s["shieldOn"]; scoreMulT = s["scoreMulT"]; fastT = s["fastT"]; fogT = s["fogT"]
	time = s["time"]; stageBannerT = s["stageBannerT"]
	_ticks = int(s["ticks"]); _hitStopTicks = int(s["hitStopTicks"])
	lastPowerKind = String(s["lastPowerKind"])
	_electricCd = s["electricCd"]; _blockWallZ = s["blockWallZ"]; _blockT = s["blockT"]; _bossStuckT = s["bossStuckT"]; _brickStuckT = s["brickStuckT"]
	hitStopT = s["hitStopT"]; lastLoot = s["lastLoot"]; lootSeq = s["lootSeq"]
	# paddle ennemi (non snapshoté, dormant) : désactivé + champs reset au switch → pas de fuite d'état.
	enemyActive = false; enemyZ = 0.0; enemyTtl = 0.0; enemyMaxSpeed = 0.0; enemyErrorAmp = 0.0; enemyId = 0
	enemy.x = 0.0; enemy.y = 0.0
	ensure_field()

func _launch_speed() -> float:
	var s := stage()
	var base: float
	if s <= 3:
		base = 1120.0 + (s - 1) * 40.0
	elif s <= 8:
		base = 1240.0 + (s - 3) * 40.0
	else:
		base = minf(1900.0, 1500.0 + (s - 8) * 20.0)
	var spdMode := 0.8 if difficulty == 0 else (1.2 if difficulty == 2 else 1.0)
	# borné par le stage : la difficulté monte avec les niveaux, pas avec une série de rebonds.
	return minf(_ball_speed_cap(s), base * spdMode * (1.0 + 0.01 * floori(s / 10.0)))

## Repose la balle SUR la raquette (statut "ready") — PAS de relance auto.
func _serve_ready() -> void:
	var b = Ball.new()
	b.reset_on_paddle(paddle.x, paddle.y, playerZ)
	balls = [b]
	_pendingLaunch = false
	glueHoldT = 0.0
	status = "ready"

func step(dt: float, input) -> void:
	# dt variable : clamp grossier (anti-spiral). Le découpage EXACT se fait par _acc/FIXED_DT ci-dessous,
	# plafonné à MAX_SUBSTEPS/frame : si l'app lagge, on DROPPE le reliquat plutôt que de spiraliser.
	if dt > 0.05:
		dt = 0.05
	events.clear()
	paddle.set_from_normalized(input.paddleX, input.paddleY)

	if input.quit and (status == "playing" or status == "paused" or status == "ready"):
		status = "title"

	if status == "intro":
		# intro en TICKS EXACTS (introT dérive du compteur → indépendant du framerate).
		_introTicks += 1
		introT = float(_introTicks) * C.FIXED_DT
		if _introTicks >= INTRO_TICKS:
			status = "title"
	elif status == "title":
		if input.menuStart > 0:
			start_game(input.menuStart)
	elif status == "gameover" or status == "win":
		if input.restart:
			if not continue_run():
				status = "title"
	elif status == "ready":
		ensure_field()
		balls[0].reset_on_paddle(paddle.x, paddle.y, playerZ)
		if input.launch:
			balls[0].launch(_launch_speed())
			_emit("launch", 0.0, _launch_speed(), balls[0].x, balls[0].y)
			status = "playing"
	elif status == "paused":
		if input.pauseToggle:
			status = "playing"
	else:
		if input.pauseToggle:
			status = "paused"
		elif _hitStopTicks > 0:
			# HIT-STOP (Nintendo) : tout figé quelques ticks après un gros impact → punch.
			# Décompte en TICKS (pas en dt) → durée IDENTIQUE quel que soit le framerate.
			_hitStopTicks = maxi(0, _hitStopTicks - 1)
			hitStopT = float(_hitStopTicks) * C.FIXED_DT
			if input.launch:
				_pendingLaunch = true # ne pas perdre un tap de lancement pendant le gel
		else:
			# Simulation au PAS FIXE (accumulateur) : cadencée FIXED_DT → identique quel que soit le
			# framerate (iOS qui droppe vs desktop). MAX_SUBSTEPS plafonne (anti spiral-of-death).
			if input.launch:
				_pendingLaunch = true
			_acc += dt
			var n := 0
			while _acc >= C.FIXED_DT and status == "playing" and n < MAX_SUBSTEPS:
				_acc -= C.FIXED_DT
				_substep(C.FIXED_DT, input)
				n += 1
			if n >= MAX_SUBSTEPS:
				_acc = 0.0   # lag sévère : on abandonne le reliquat (pas de rattrapage qui figerait l'app)

	input.launch = false
	input.restart = false
	input.pauseToggle = false
	input.quit = false
	input.menuStart = 0

func _substep(dt: float, input) -> void:
	_ticks += 1
	time = float(_ticks) * C.FIXED_DT   # temps CALCULÉ (pas accumulé) → aucune dérive flottante
	# Timers gameplay AU PAS FIXE (déplacés de step) : indépendants du framerate.
	if stageBannerT > 0:
		stageBannerT = maxf(0.0, stageBannerT - dt)
	stageTime -= dt
	if stageTime <= 0:
		stageTime = C.stage_time_budget(stage())
		timeoutCount += 1
		if stage() >= 3 or timeoutCount > 2:
			_lose_life()
	if twinActive:
		twinTtl -= dt
		if twinTtl <= 0:
			twinActive = false
	if pierceT > 0:
		pierceT = maxf(0.0, pierceT - dt)
	if scoreMulT > 0:
		scoreMulT = maxf(0.0, scoreMulT - dt)
	if fastT > 0:
		fastT = maxf(0.0, fastT - dt)
	if fogT > 0:
		fogT = maxf(0.0, fogT - dt)
	var padMode := 2.0 if difficulty == 0 else (0.5 if difficulty == 2 else 1.0)
	paddle.levelScale = padMode * maxf(0.45, 1.0 - 0.01 * floori((stage() - 1) / 2.0))
	_advance_forward(dt, input.throttle)
	if combo > 0:
		comboTimer -= dt
		if comboTimer <= 0:
			combo = 0
	if twinActive:
		_update_twin(dt)
	ensure_field()

	if balls.any(func(b): return b.stuck):
		glueHoldT += dt
	else:
		glueHoldT = 0.0
	if glue:
		glueTtl -= dt
		if glueTtl <= 0:
			glue = false
			glueTtl = 0.0
	var autoRelease := glueHoldT >= GLUE_HOLD_S

	var survivors: Array = []
	for b in balls:
		if b.stuck:
			b.reset_on_paddle(paddle.x, paddle.y, playerZ)
			if _pendingLaunch or autoRelease:
				b.launch(_launch_speed())
				_emit("launch", 0.0, _launch_speed(), b.x, b.y)
				glueHoldT = 0.0
				_pendingLaunch = false
			survivors.append(b)
			continue
		var h = b.integrate(dt, world.HALF_W, world.HALF_H)  # dims INJECTÉES (découplé du global)
		_apply_magnets(b, dt)
		var depth = b.z - playerZ
		if h["x"]:
			_emit("wallX", depth, _sp(b), b.x, b.y, 0, Level.mat_of(b.z))
		if h["y"]:
			_emit("wallY", depth, _sp(b), b.x, b.y, 0, Level.mat_of(b.z))
		_collide_gates(b)
		_collide_obstacles(b)
		if b.vz > 0 and b.z - playerZ > C.DRAW_DISTANCE:
			b.z = playerZ + C.DRAW_DISTANCE
			b.vz = _cap_ball_speed(-abs(b.vz))
			_emit("far", b.z - playerZ, _sp(b), b.x, b.y)
		if _resolve_ball(b):
			continue
		survivors.append(b)
	balls = survivors
	if not balls.any(func(b): return b.stuck):
		_pendingLaunch = false

	if enableEnemyPaddle:
		_update_enemy(dt)
	_collect_powerups()
	if balls.size() == 0 and status == "playing":
		_lose_life()

	var st := stage()
	if st > _prevStage:
		score += floori(stageTime) * C.TIME_BONUS
		stageTime = C.stage_time_budget(st) + min(12, max(0, floori(stageTime * 0.35)))
		stageBannerT = 2.4
		_prevStage = st
		_emit("levelup", 0.0, 0.0, 0.0, 0.0)
		# CAMPAGNE FINIE : franchir le dernier stage = VICTOIRE ("Ultimate Light").
		if not endless and st > FINAL_STAGE:
			status = "win"
			_emit("win", 0.0, 0.0, 0.0, 0.0)

func _advance_forward(dt: float, throttle: float) -> void:
	_electricCd = maxf(0.0, _electricCd - dt)
	var speed := C.BASE_DRIFT + C.FORWARD_SPEED * maxf(0.0, throttle)
	var fwdVz := INF
	for b in balls:
		if b.stuck or b.vz <= 0:
			continue
		var ahead = b.z - playerZ
		if ahead > 0 and ahead < 320:
			fwdVz = minf(fwdVz, b.vz)
	if fwdVz != INF:
		speed = minf(speed, fwdVz * 0.85)
	var before := playerZ
	var target := playerZ + speed * dt
	var boss = _find_first(obstacles, func(o): return o.get("boss") != null and not o.get("broken") and o["z"] > playerZ)
	if boss != null:
		var capZ: float = boss["z"] - C.BOSS_MARGIN
		if target > capZ:
			target = capZ
		if throttle > 0 and playerZ >= capZ - 4:
			_bossStuckT += dt
			if _bossStuckT > 6:
				boss["broken"] = true
				wallsBroken += 1
				var gained = (5000 if boss["boss"] == 6 else 1500) + stage() * 40
				score += gained
				_emit("break", boss["z"] - playerZ, 0.0, boss["x"], boss["y"], gained)
				gates = gates.filter(func(g): return not (g.get("bossWall") and g["z"] > boss["z"] and g["z"] - boss["z"] < C.STAGE_SPAN))
				_bossStuckT = 0.0
		else:
			_bossStuckT = 0.0
	else:
		_bossStuckT = 0.0
	# MUR DE BRIQUES : le gate brickWall est un MARQUEUR logique, pas un vrai mur rendu/collision.
	# Les briques portent seules le blocage ; le marqueur se clear quand une balle a franchi le plan.
	# Les gates normales/multi ne sont clearées que dans _collide_gates, au moment exact où la balle passe
	# dans l'ouverture. Ici on ne garde que le marqueur brickWall, dont les briques portent la collision.
	for w in gates:
		if w.get("cleared") or w.get("bossWall") or w.get("brickWall") == null:
			continue
		for b in balls:
			if not b.stuck and b.z >= w["z"]:
				w["cleared"] = true
				break
	var wallZ := INF
	for w in gates:
		if w.get("cleared") or w.get("bossWall") or w.get("brickWall") != null or w["z"] <= playerZ or w["z"] - playerZ > C.DRAW_DISTANCE:
			continue
		if w["z"] < wallZ:
			wallZ = w["z"]
	# ANTI-TRICHE (David) : le couloir ne DÉPASSE PAS un obstacle non cassé tant qu'une balle active est
	# encore côté proche DANS son empreinte. En multi-balles, une balle passée ne doit pas traîner les autres
	# à travers le plein. Filet STUCK_DEATH_S si ça reste bloqué.
	var obZ := INF
	for o in obstacles:
		if o.get("broken") or o.get("boss") != null:
			continue
		var oz3: float = float(o["z"])
		if oz3 <= playerZ or oz3 - playerZ > C.DRAW_DISTANCE or oz3 >= obZ:
			continue
		if not Level.obstacle_active(o, time):
			continue
		var c := {"x": paddle.x, "y": o["y"]} if o.get("track") else Level.obstacle_center(o, time)
		var blocks_ball := false
		for b in balls:
			if b.stuck or b.z > oz3 + C.BALL_R:
				continue
			if absf(b.x - float(c["x"])) <= float(o["w"]) / 2.0 + C.BALL_R and absf(b.y - float(c["y"])) <= float(o["h"]) / 2.0 + C.BALL_R:
				blocks_ball = true
				break
		if blocks_ball:
			obZ = oz3
	if obZ < wallZ:
		wallZ = obZ
	if wallZ != INF:
		var capZ := wallZ - C.GATE_MARGIN
		if target > capZ:
			target = maxf(playerZ, capZ)
			# Plus AUCUN passage en force (anti-triche). MAIS anti-BOUCLE-INFINIE : coince trop longtemps
			# contre le mur (la balle ne franchit jamais le trou) -> on PERD une vie et on rejoue. Honnete
			# (le mur n'est PAS s/franchi), et la demo/le joueur ne tournent plus en boucle infinie.
			if throttle > 0 and playerZ >= capZ - 2:
				if absf(wallZ - _blockWallZ) < 1.0:
					_blockT += dt
				else:
					_blockWallZ = wallZ
					_blockT = 0.0
				if _blockT > STUCK_DEATH_S:
					_blockWallZ = -1.0
					_blockT = 0.0
					_lose_life()
			else:
				_blockT = 0.0
		else:
			_blockWallZ = -1.0
			_blockT = 0.0
	else:
		_blockWallZ = -1.0
		_blockT = 0.0
	playerZ = target
	boostFx = dt > 0 and (playerZ - before) / dt > C.FORWARD_SPEED * 1.3
	if _electricCd <= 0:
		for o in obstacles:
			if not o.get("electric") or o.get("broken"):
				continue
			if before < o["z"] and playerZ >= o["z"] and Level.obstacle_active(o, time):
				var ec := Level.obstacle_center(o, time)
				if abs(paddle.y - ec["y"]) <= o["h"] / 2.0 + paddle.halfH:
					paddle.halfW = maxf(PADDLE_MIN, paddle.halfW * 0.8)
					paddle.halfH = maxf(PADDLE_MIN, paddle.halfH * 0.8)
					_electricCd = 0.6
					# l'électrique RÉTRÉCIT la raquette (pénalité) mais ne TUE PAS → on n'émet PAS « lose »
					# (son de mort trompeur, signalé par l'audit Codex) ; l'event « electric » a déjà son retour.
					_emit("electric", o["z"] - playerZ, 0.0, paddle.x, paddle.y)
					break
	_scoreF += maxf(0.0, playerZ - before)
	var pts := floori(_scoreF)
	if pts > 0:
		score += pts
		_scoreF -= pts

func _update_twin(dt: float) -> void:
	var target = null
	var best := INF
	for b in balls:
		if b.stuck:
			continue
		var d = b.z - playerZ
		if d >= 0 and d < best:
			best = d
			target = b
	var k := minf(1.0, dt * 5.0)
	twin.x += ((target.x if target != null else 0.0) - twin.x) * k
	twin.y += ((target.y if target != null else 0.0) - twin.y) * k

## PADDLE ENNEMI : s'active depuis un marqueur proche (balle sortante), poursuit la bille à vitesse
## BORNÉE + erreur déterministe, la RENVOIE une fois vers le joueur, puis disparaît.
func _update_enemy(dt: float) -> void:
	if not enemyActive:
		for m in enemyMarkers:
			if m.get("used"):
				continue
			var depth: float = m["z"] - playerZ
			if depth > 300.0 and depth < 1600.0 and _has_outgoing_ball_before(m["z"]):
				enemyActive = true
				enemyZ = m["z"]
				enemyTtl = m["duration"]
				enemy.halfW = m["halfW"]
				enemy.halfH = m["halfH"]
				enemyMaxSpeed = m["maxSpeed"]
				enemyErrorAmp = m["errorAmp"]
				enemyId = int(m["id"])
				enemy.x = 0.0
				enemy.y = 0.0
				m["used"] = true
				break
		return
	enemyTtl -= dt
	if enemyTtl <= 0.0 or playerZ > enemyZ + 80.0:
		enemyActive = false
		return
	# POURSUITE : prédit le point d'arrivée de la balle sortante au plan enemyZ (repli parois)
	var tb = _outgoing_ball_for_enemy()
	if tb != null:
		var thit: float = (enemyZ - tb.z) / maxf(1.0, tb.vz)
		var px: float = DemoBot._fold(tb.x + tb.vx * thit, world.paddle_lim_x())
		var py: float = DemoBot._fold(tb.y + tb.vy * thit, world.paddle_lim_y())
		var slot: int = int(time / C.FIXED_DT) / 24    # erreur déterministe par slots de ticks (pas randf)
		px += sin(float(enemyId % 1000) * 0.013 + float(slot) * 1.7) * enemyErrorAmp
		py += cos(float(enemyId % 997) * 0.017 + float(slot) * 1.3) * enemyErrorAmp
		var limX: float = maxf(0.0, world.HALF_W - enemy.eff_hw())
		var limY: float = maxf(0.0, world.HALF_H - enemy.eff_hh())
		enemy.x = move_toward(enemy.x, clampf(px, -limX, limX), enemyMaxSpeed * dt)
		enemy.y = move_toward(enemy.y, clampf(py, -limY, limY), enemyMaxSpeed * dt)
	# RENVOI : une balle sortante traverse enemyZ et est couverte → repart vers le joueur (un seul coup)
	for b in balls:
		if b.stuck or b.vz <= 0:
			continue
		if b.prevZ < enemyZ and b.z >= enemyZ and enemy.covers(b.x, b.y, C.BALL_R):
			var speed: float = minf(_ball_speed_cap(), maxf(abs(b.vz) * 1.05, C.INITIAL_VZ))
			var travel: float = maxf(0.2, (enemyZ - playerZ) / speed)
			var es: int = int(time / C.FIXED_DT)
			var tx: float = paddle.x + sin(float(enemyId) * 0.011 + float(es) * 0.07) * paddle.eff_hw() * 0.6
			var ty: float = paddle.y + cos(float(enemyId) * 0.019 + float(es) * 0.05) * paddle.eff_hh() * 0.6
			b.vx = clampf((tx - b.x) / travel, -C.MAX_SIDE_V, C.MAX_SIDE_V)
			b.vy = clampf((ty - b.y) / travel, -C.MAX_SIDE_V, C.MAX_SIDE_V)
			b.vz = -speed
			b.z = enemyZ - 1.0
			enemyActive = false   # pic de difficulté, pas de boucle punitive
			_emit("enemyPaddle", enemyZ - playerZ, _sp(b), b.x, b.y)
			break

func _has_outgoing_ball_before(z: float) -> bool:
	for b in balls:
		if not b.stuck and b.vz > 0 and b.z < z:
			return true
	return false

func _outgoing_ball_for_enemy():
	var best = null
	var bz := INF
	for b in balls:
		if b.stuck or b.vz <= 0 or b.z >= enemyZ:
			continue
		if b.z < bz:
			bz = b.z
			best = b
	return best

func _collide_gates(b) -> void:
	for g in gates:
		if g.get("cleared"):
			continue
		if abs(g["z"] - b.z) > COLLIDE_BROAD and abs(g["z"] - b.prevZ) > COLLIDE_BROAD:
			continue
		var st := _swept_t(b.prevZ, b.z, float(g["z"]))
		if st < 0.0:
			continue
		var fwd: bool = b.vz > 0.0   # direction avant rebond → cleared seulement si la bille AVANCE
		# Position XY interpolée au franchissement (swept) → fini le tunneling latéral au bord du trou.
		var hx: float = b.x + (b.x - b._prevX) * st
		var hy: float = b.y + (b.y - b._prevY) * st
		if g.get("brickWall") != null:
			continue   # mur de briques : ce sont les BRIQUES (obstacles) qui bloquent, pas ce gate marqueur
		if g.get("kind") == "multi":
			# MUR MULTI-CARTES : passe si la bille ne heurte aucune plaque FERMÉE au tick courant.
			if not Level.gate_multi_blocks_ball(g, hx, hy, Level.tick_of(time), C.BALL_R, world.dims()):
				if fwd:
					g["cleared"] = true
					combo += 1
					comboTimer = 3.0
					var gained_m: int = C.POINTS_VOLLEY * min(combo, 20)
					score += _gain(gained_m)
					_emit("cleared", g["z"] - playerZ, _sp(b), hx, hy, gained_m)
				continue
			if fwd:
				b.vz = -_prox_return(abs(b.vz), g["z"])
				b.z = g["z"] - 1
			else:
				b.vz = _cap_ball_speed(abs(b.vz))
				b.z = g["z"] + 1
			g["flashAt"] = time
			_emit("gate", g["z"] - playerZ, _sp(b), b.x, b.y, 0, Level.mat_of(g["z"]))
			continue
		var gap := Level.gate_gap(g, time)
		var through = abs(hx - gap["x"]) <= gap["hw"] - C.BALL_R and abs(hy - gap["y"]) <= gap["hh"] - C.BALL_R
		if through:
			if fwd:
				g["cleared"] = true
				combo += 1
				comboTimer = 3.0
				var gained_g: int = C.POINTS_VOLLEY * min(combo, 20)
				score += _gain(gained_g)
				_emit("cleared", g["z"] - playerZ, _sp(b), hx, hy, gained_g)
			continue
		if fwd:
			b.vz = -_prox_return(abs(b.vz), g["z"])
			b.z = g["z"] - 1
		else:
			b.vz = _cap_ball_speed(abs(b.vz))
			b.z = g["z"] + 1
		g["flashAt"] = time
		_emit("gate", g["z"] - playerZ, _sp(b), b.x, b.y, 0, Level.mat_of(g["z"]))

func _apply_magnets(b, dt: float) -> void:
	if magnets.size() == 0:
		return
	var touched := false
	for m in magnets:
		var dz: float = abs(b.z - m["z"])
		if dz > m["zr"]:
			continue
		touched = true
		var k: float = (1.0 - dz / m["zr"]) * m["strength"] * dt
		if m["side"] == 0:
			b.vx -= k
		elif m["side"] == 1:
			b.vx += k
		elif m["side"] == 2:
			b.vy -= k
		else:
			b.vy += k
	if touched:
		b.vx = clampf(b.vx, -C.MAX_SIDE_V, C.MAX_SIDE_V)
		b.vy = clampf(b.vy, -C.MAX_SIDE_V, C.MAX_SIDE_V)

func _gain(n: int) -> int:
	return n * 2 if scoreMulT > 0 else n

## Une brique d'un MUR forçant a été cassée : incrémente le compteur du gate et OUVRE (cleared) à ~45 %.
func _hit_brick_wall(group) -> void:
	# Compteur de briques cassées (stats/score). L'OUVERTURE ne se fait PLUS ici : le mur s'ouvre quand la
	# balle a PERCÉ un trou et l'a TRAVERSÉ (cap normal + anti-yoyo). Fini le faux-clear à 45 % et l'effondrement.
	for g in gates:
		if g.get("brickWall") != group or g.get("cleared"):
			continue
		g["brokenCount"] = (g["brokenCount"] if g.get("brokenCount") != null else 0) + 1
		return

## Hit SWEPT : la bille traverse-t-elle le plan z=planeZ sur ce tick, et à quelle fraction ?
## Retourne la fraction t∈[0,1] du segment [prevZ→z] où le plan est atteint, ou -1 si pas de franchissement.
## Gère AUSSI le cas dégénéré où la bille est déjà PILE sur le plan (t=0) → pas de tunneling résiduel.
static func _swept_t(prevZ: float, z: float, planeZ: float) -> float:
	if prevZ < planeZ and z >= planeZ:
		var dz := z - prevZ
		return 0.0 if dz <= 0.0 else (planeZ - prevZ) / dz
	if prevZ > planeZ and z <= planeZ:
		var dz2 := prevZ - z
		return 0.0 if dz2 <= 0.0 else (prevZ - planeZ) / dz2
	# bille déjà à l'intérieur (obstacle apparu/déplacé sur elle, ou tick nul) → collision immédiate
	if absf(z - planeZ) < 1.0:
		return 0.0
	return -1.0

func _collide_obstacles(b) -> void:
	for o in obstacles:
		if o.get("broken"):
			continue
		if abs(o["z"] - b.z) > COLLIDE_BROAD and abs(o["z"] - b.prevZ) > COLLIDE_BROAD:
			continue
		var st := _swept_t(b.prevZ, b.z, float(o["z"]))
		if st < 0.0:
			continue
		var fwd: bool = b.vz > 0.0   # direction de franchissement (avant rebond) → sens du repositionnement
		if not Level.obstacle_active(o, time):
			continue
		# Position XY de la bille AU MOMENT du franchissement (interpolation) → fini le tunneling
		# quand la bille est rapide en latéral (elle était testée en fin de tick, à la mauvaise abscisse).
		var c := {"x": paddle.x, "y": o["y"]} if o.get("track") else Level.obstacle_center(o, time)
		var hitX: float = b.x + (b.x - b._prevX) * st   # _prevX = position XY au tick précédent (cf Ball)
		var hitY: float = b.y + (b.y - b._prevY) * st
		if not (abs(hitX - c["x"]) <= o["w"] / 2.0 + C.BALL_R and abs(hitY - c["y"]) <= o["h"] / 2.0 + C.BALL_R):
			# repli : teste aussi la position courante (balle lente / déjà au contact)
			if not (abs(b.x - c["x"]) <= o["w"] / 2.0 + C.BALL_R and abs(b.y - c["y"]) <= o["h"] / 2.0 + C.BALL_R):
				continue
		if pierceT > 0 and o.get("boss") == null:
			o["broken"] = true
			wallsBroken += 1
			if o.get("wallGroup") != null:
				_hit_brick_wall(o["wallGroup"])
			combo += 1
			comboTimer = 3.0
			var gained = C.POINTS_BRICK * min(combo, 20) if o.get("kind") == "brick" else 100
			score += _gain(gained)
			if o.get("drops") != null:
				powerups.append(Level._pow({"z": o["z"], "x": o["x"], "y": o["y"], "kind": o["drops"], "taken": false}))
			_emit("break", o["z"] - playerZ, _sp(b), b.x, b.y, gained)
			continue
		if o.get("hp") != null:
			o["hp"] -= 1
			if o["hp"] <= 0:
				o["broken"] = true
				wallsBroken += 1
				if o.get("wallGroup") != null:
					_hit_brick_wall(o["wallGroup"])
				if o.get("boss") != null:
					var gained = (5000 if o["boss"] == 6 else 1500) + stage() * 40
					score += _gain(gained)
					lives = int(min(99, lives + 1))
					_punch(0.08) # hit-stop ÉPAIS sur la mise à mort du boss (Nintendo)
					_emit("break", o["z"] - playerZ, _sp(b), b.x, b.y, gained)
					_emit("levelup", 0.0, 0.0, paddle.x, paddle.y)
					gates = gates.filter(func(g): return not (g.get("bossWall") and g["z"] > o["z"] and g["z"] - o["z"] < C.STAGE_SPAN))
					continue # boss : pas de rebond (il gère son propre mur)
				elif o.get("kind") == "brick":
					combo += 1
					comboTimer = 3.0
					var gained = C.POINTS_BRICK * min(combo, 20)
					score += _gain(gained)
					if o.get("drops") != null:
						powerups.append(Level._pow({"z": o["z"], "x": o["x"], "y": o["y"], "kind": o["drops"], "taken": false}))
					_emit("break", o["z"] - playerZ, _sp(b), b.x, b.y, gained)
				else:
					var gained = 100
					score += _gain(gained)
					_emit("break", o["z"] - playerZ, _sp(b), b.x, b.y, gained)
				# REBOND AU COUP FATAL : la brique disparaît mais renvoie la balle (pas de traversée).
				if fwd:
					b.vz = _cap_ball_speed(-abs(b.vz))
					b.z = o["z"] - 1
				else:
					b.vz = _cap_ball_speed(abs(b.vz))
					b.z = o["z"] + 1
				continue
		if o.get("kind") == "bumper":
			var c2 := Level.obstacle_center(o, time)
			var dx: float = b.x - c2["x"]
			var dy: float = b.y - c2["y"]
			var d: float = sqrt(dx * dx + dy * dy)
			if d == 0.0:
				d = 1.0
			b.vx = (dx / d) * 600.0
			b.vy = (dy / d) * 600.0
			b.vz = _cap_ball_speed((-1.0 if fwd else 1.0) * (abs(b.vz) * 1.25 + 220.0))
			b.z = (o["z"] - 1.0) if fwd else (o["z"] + 1.0)   # REPOSITIONNE côté origine du franchissement (anti double-rebond gate↔obstacle)
			score += 50
			_emit("obstacle", o["z"] - playerZ, _sp(b), b.x, b.y)
			continue
		if fwd:
			b.vz = -_prox_return(abs(b.vz), o["z"])
			b.z = o["z"] - 1
		else:
			b.vz = _cap_ball_speed(abs(b.vz))
			b.z = o["z"] + 1
		_emit("electric" if o.get("electric") else "obstacle", o["z"] - playerZ, _sp(b), b.x, b.y, 0, Level.mat_of(o["z"]))

func _collect_powerups() -> void:
	for p in powerups:
		if p.get("taken"):
			continue
		if playerZ >= p["z"] and paddle.covers(p["x"], p["y"], 30):
			p["taken"] = true
			lastPowerKind = String(p["kind"])   # couleur du cadre raquette = ce power-up
			score += C.POINTS_POWERUP
			_emit("powerup", 0.0, 0.0, p["x"], p["y"], C.POINTS_POWERUP)
			match p["kind"]:
				"life":
					lives = int(min(9, lives + 1))
				"bigger":
					paddle.halfW = minf(PADDLE_MAX_W, paddle.halfW * 1.3)
					paddle.halfH = minf(PADDLE_MAX_H, paddle.halfH * 1.3)
				"smaller":
					paddle.halfW = maxf(PADDLE_MIN, paddle.halfW * 0.75)
					paddle.halfH = maxf(PADDLE_MIN, paddle.halfH * 0.75)
				"glue":
					glue = true
					glueTtl = 5.0
				"slow":
					for b in balls:
						if not b.stuck:
							b.vx *= 0.6
							b.vy *= 0.6
							b.vz *= 0.6
				"multi":
					_spawn_multi()
				"twin":
					twinActive = true
					twinTtl = TWIN_TIME
					twin.x = paddle.x
					twin.y = paddle.y
				"pierce":
					pierceT = 7.0
				"shield":
					shieldOn = true
				"x2":
					scoreMulT = 12.0
				"fast":
					for b in balls:
						if not b.stuck:
							b.vz = _cap_ball_speed(b.vz * 1.4)
					fastT = 4.0
				"fog":
					fogT = 5.0
			lastLoot = p["kind"]
			lootSeq += 1

func _spawn_multi() -> void:
	var src = _find_first(balls, func(b): return not b.stuck)
	if src == null:
		return
	var add: int = int(min(2, MAX_BALLS - balls.size()))
	for k in range(add):
		var nb = Ball.new()
		nb.stuck = false
		nb.x = src.x
		nb.y = src.y
		nb.z = src.z
		nb.prevZ = src.prevZ
		var ang := (k + 1) * 0.6
		nb.vx = clampf(src.vx + cos(ang) * 200.0 * (-1.0 if k % 2 else 1.0), -C.MAX_SIDE_V, C.MAX_SIDE_V)
		nb.vy = clampf(src.vy + sin(ang) * 200.0, -C.MAX_SIDE_V, C.MAX_SIDE_V)
		nb.vz = minf(_ball_speed_cap(), maxf(C.INITIAL_VZ * 0.6, abs(src.vz) if src.vz != 0.0 else C.INITIAL_VZ))
		balls.append(nb)

func _resolve_ball(b) -> bool:
	if b.stuck or b.z > playerZ:
		return false
	if paddle.covers(b.x, b.y, C.BALL_R):
		_hit_ball(b, paddle, false)
		return false
	if twinActive and twin.covers(b.x, b.y, C.BALL_R):
		_hit_ball(b, twin, true)
		return false
	return true

func _hit_ball(b, pad: Paddle, isTwin: bool) -> void:
	volleys += 1
	combo += 1
	comboTimer = 3.0
	var gained = C.POINTS_VOLLEY * min(combo, 20)
	score += _gain(gained)
	_emit("paddle", 0.0, _sp(b), b.x, b.y, gained)
	if glue and not isTwin:
		glue = false
		b.reset_on_paddle(paddle.x, paddle.y, playerZ)
		return
	var offX = b.x - pad.x
	var offY = b.y - pad.y
	# CLUTCH (Nintendo juice) : rattrapage DE JUSTESSE au bord de la raquette → bonus + PERFECT +
	# hit-stop. Récompense le skill (sauvetage in extremis), pas le jeu passif au centre.
	if not isTwin and (abs(offX) > pad.eff_hw() * 0.78 or abs(offY) > pad.eff_hh() * 0.78):
		var bonus := _gain(120)
		score += bonus
		_emit("perfect", 0.0, _sp(b), b.x, b.y, bonus)
		_punch(0.05)
	b.vx = clampf(offX * C.PAD_SIDE_MULT, -C.MAX_SIDE_V, C.MAX_SIDE_V)
	b.vy = clampf(offY * C.PAD_SIDE_MULT, -C.MAX_SIDE_V, C.MAX_SIDE_V)
	# LIFT + EFFET (ping-pong) : la vitesse de la raquette au contact s'AJOUTE (lift) et imprime un SPIN
	# qui courbe la trajectoire. Le bot se stabilise avant le catch → vitesse ~0 → peu d'effet (visée OK).
	if not isTwin:
		b.vx = clampf(b.vx + pad.vx * C.PAD_LIFT, -C.MAX_SIDE_V, C.MAX_SIDE_V)
		b.vy = clampf(b.vy + pad.vy * C.PAD_LIFT, -C.MAX_SIDE_V, C.MAX_SIDE_V)
		b.spin = pad.vx * C.PAD_SPIN
		b.spin_y = pad.vy * C.PAD_SPIN
	else:
		b.spin = 0.0
		b.spin_y = 0.0
	b.vz = minf(_ball_speed_cap(), abs(b.vz) * C.SPEED_GAIN)
	b.z = playerZ + 1
	# CHANFREIN 45° au BORD de la raquette : taper avec le bord DÉVIE FORT la balle (jusqu'à ~45°,
	# proportionnel à la vitesse) → permet de DÉGAGER la balle d'un blocage + faire des effets.
	# la visée) et de faire des effets. Au-delà de 72 % du bord, ça rampe jusqu'à un renvoi à ~45°.
	var ex: float = offX / maxf(pad.eff_hw(), 1.0)
	var ey: float = offY / maxf(pad.eff_hh(), 1.0)
	var vzm: float = absf(b.vz)
	if not isTwin and absf(ex) > 0.72:
		var kc: float = signf(ex) * vzm * smoothstep(0.72, 1.0, absf(ex))
		b.vx = clampf(b.vx + kc, -maxf(C.MAX_SIDE_V, vzm), maxf(C.MAX_SIDE_V, vzm))
	if not isTwin and absf(ey) > 0.72:
		var kcy: float = signf(ey) * vzm * smoothstep(0.72, 1.0, absf(ey))
		b.vy = clampf(b.vy + kcy, -maxf(C.MAX_SIDE_V, vzm), maxf(C.MAX_SIDE_V, vzm))
	# ANTI-BLOCAGE : à vitesse MAX et balle quasi tout droit (volley sur place) → coup de côté
	# déterministe → la balle PART dans un sens au lieu de rester coincée au centre.
	if not isTwin and b.vz >= _ball_speed_cap() * 0.985 and absf(b.vx) < 140.0 and absf(b.vy) < 140.0:
		b.vx += (1.0 if volleys % 2 == 0 else -1.0) * 320.0

func _lose_life() -> void:
	if shieldOn:
		shieldOn = false
		_emit("levelup", 0.0, 0.0, paddle.x, paddle.y)
		_serve_ready()
		return
	combo = 0
	_emit("lose", 0.0, 0.0, paddle.x, paddle.y)
	if infiniteLives:
		_serve_ready()
		return
	lives -= 1
	if numPlayers == 2:
		_snaps[active] = _capture()
		var other := 1 if active == 0 else 0
		if _snaps[other]["lives"] > 0:
			active = other
			_restore(_snaps[other])
			combo = 0
			comboTimer = 0.0
			_acc = 0.0
			_pendingLaunch = false
			glueHoldT = 0.0
			var b = Ball.new()
			b.reset_on_paddle(paddle.x, paddle.y, playerZ)
			balls = [b]
			status = "ready"
			return
		if lives <= 0:
			status = "gameover"
			_emit("gameover")
		else:
			_serve_ready()
	else:
		if lives <= 0:
			status = "gameover"
			_emit("gameover")
		else:
			_serve_ready()
