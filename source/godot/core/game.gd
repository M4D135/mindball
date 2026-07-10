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
const EditorLevel := preload("res://core/editor_level.gd")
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
const COLLISION_SLOP := 4.0
const GLUE_HOLD_S := 2.0
const FINAL_STAGE := 50  # campagne finie : franchir le stage 50 = VICTOIRE ("Ultimate Light"), sauf mode endless

# --- état joueur courant ---
var balls: Array = []
var paddle: Paddle = Paddle.new()
var twin: Paddle = Paddle.new()
## Dimensions physiques du tunnel courant (découple le cœur des globaux C.HALF_W/H).
## Le runtime peut les recalculer sur rotation mobile sans relancer la balle.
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
var campaignRecovery := false  # campagne finie : récupération saine entre stages/chapitres, jamais en Infini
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
var finishes: Array = []   # lignes d'arrivée (éditeur) : franchies par le couloir = win
var lastPowerKind := ""   # dernier power-up ramassé → couleur du cadre raquette (rendu)
var _genTo := 0
var _prevStage := 1
var _fieldTick := 0
var _snaps: Array = []
var _acc := 0.0
var _scoreF := 0.0
var editorPack = null          # null = campagne procedurale; Dictionary = pack fait main par l'editeur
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
	var paddle_half := minf(paddle.halfW, paddle.halfH)
	var twin_half := minf(twin.halfW, twin.halfH)
	world = WorldConfig.new(half_w, half_h)
	_assign_world(paddle)
	_assign_world(twin)
	_assign_world(enemy)
	var max_side := minf(PADDLE_MAX_W, PADDLE_MAX_H)
	max_side = minf(max_side, world.HALF_W * 0.72)
	max_side = minf(max_side, world.HALF_H * 0.65)
	if paddle_half <= 0.0:
		paddle_half = _base_paddle_half()
	if twin_half <= 0.0:
		twin_half = _base_paddle_half()
	paddle_half = clampf(paddle_half, PADDLE_MIN, max_side)
	twin_half = clampf(twin_half, PADDLE_MIN, max_side)
	paddle.halfW = paddle_half; paddle.halfH = paddle_half
	twin.halfW = twin_half; twin.halfH = twin_half

func _base_paddle_hw() -> float:
	return _base_paddle_half()

func _base_paddle_hh() -> float:
	return _base_paddle_half()

func _base_paddle_half() -> float:
	var side := minf(DEF_HW, DEF_HH)
	var max_side := minf(PADDLE_MAX_W, PADDLE_MAX_H)
	max_side = minf(max_side, world.HALF_W * 0.72)
	max_side = minf(max_side, world.HALF_H * 0.65)
	return clampf(side, PADDLE_MIN, max_side)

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

func set_editor_pack(pack) -> void:
	editorPack = null if pack == null else EditorLevel.normalize_pack(pack)
	rebuild_field()

func clear_editor_pack() -> void:
	editorPack = null
	rebuild_field()

func editor_level_count() -> int:
	if editorPack == null:
		return 0
	return int(editorPack["levels"].size())

func current_editor_level():
	if editorPack == null or editorPack["levels"].is_empty():
		return null
	var idx := clampi(stage() - 1, 0, editorPack["levels"].size() - 1)
	return editorPack["levels"][idx]

func editor_theme():
	var lvl = current_editor_level()
	return null if lvl == null else lvl["theme"]

## Thème d'éditeur d'un STAGE PRÉCIS (pour la couleur PAR POSITION : le rendu colore chaque élément
## selon SON niveau, pas le niveau courant — plus de bascule de décor au passage).
func editor_theme_at(stage_num: int):
	if editorPack == null or editorPack["levels"].is_empty():
		return null
	var idx := clampi(stage_num - 1, 0, editorPack["levels"].size() - 1)
	return editorPack["levels"][idx]["theme"]

# --- accesseurs (étaient des getters TS) ---
## LONGUEURS DE NIVEAU VARIABLES (pack éditeur seulement — le procédural garde la formule = golden intact).
func editor_level_span(idx: int) -> float:
	if editorPack == null or idx < 0 or idx >= editorPack["levels"].size():
		return C.STAGE_SPAN
	return maxf(4800.0, float(editorPack["levels"][idx].get("span", C.STAGE_SPAN)))

## Base z ABSOLUE du niveau idx = somme des longueurs des niveaux précédents.
func editor_level_base(idx: int) -> float:
	if editorPack == null:
		return float(idx) * C.STAGE_SPAN
	var b := 0.0
	for i in range(mini(idx, editorPack["levels"].size())):
		b += editor_level_span(i)
	return b

## Index (0-based) du niveau contenant z. Pack éditeur : segments cumulés ; sinon formule.
func stage_index_at(z: float) -> int:
	if editorPack == null:
		return maxi(0, floori(z / C.STAGE_SPAN))
	var b := 0.0
	for i in range(editorPack["levels"].size()):
		b += editor_level_span(i)
		if z < b:
			return i
	return maxi(0, editorPack["levels"].size() - 1)

func stage() -> int:
	if editorPack != null:
		return stage_index_at(playerZ) + 1
	return floori(playerZ / C.STAGE_SPAN) + 1
func level_number() -> int:
	return stage()
func theme_index() -> int:
	var n: int = C.THEMES.size()
	return ((stage() - 1) % n + n) % n
func is_challenge() -> bool:
	return Level.is_challenge_stage(stage() - 1)
func light_mode() -> String:
	var et = editor_theme()
	if et != null:
		return String(et.get("light", "normal"))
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
	if editorPack != null:
		var i := stage_index_at(playerZ)
		return clampf((playerZ - editor_level_base(i)) / editor_level_span(i), 0.0, 1.0)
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
	# RAMPE ADOUCIE (David « elle accélère trop, vite injouable ») : bases ~un cran plus bas + deltas ~-40 %.
	if s <= 3:
		cap = 1300.0 + float(s - 1) * 50.0
	elif s <= 8:
		cap = 1400.0 + float(s - 3) * 60.0
	elif s <= 20:
		cap = 1700.0 + float(s - 8) * 40.0
	else:
		cap = 2180.0 + float(s - 20) * 15.0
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
	while true:
		if editorPack != null:
			if _genTo >= int(editorPack["levels"].size()) or editor_level_base(_genTo) >= horizon:
				break
		elif _genTo * C.STAGE_SPAN >= horizon:
			break
		var c = _editor_chunk(_genTo)
		if c == null:
			c = Level.gen_chunk(_genTo, seedNum, world.dims())
		gates.append_array(c["gates"])
		if editorPack == null and enableMultiWalls:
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
		if editorPack == null and enableEnemyPaddle:
			enemyMarkers.append_array(Level.gen_enemy_paddles(_genTo, seedNum, world.dims()))
		obstacles.append_array(c["obstacles"])
		powerups.append_array(c["powerups"])
		magnets.append_array(c["magnets"])
		finishes.append_array(c.get("finishes", []))   # lignes d'arrivée (chunks éditeur ; procédural = absent)
		_genTo += 1
	var back := playerZ - CULL_BEHIND
	if gates.size() and gates[0]["z"] < back:
		gates = gates.filter(func(g): return g["z"] >= back)
	_fieldTick += 1
	if _fieldTick % 20 == 0:
		obstacles = obstacles.filter(func(o): return o["z"] >= back and not o.get("broken"))
		powerups = powerups.filter(func(p): return p["z"] >= back and not p.get("taken"))
		magnets = magnets.filter(func(m): return m["z"] + m["zr"] >= back)
		enemyMarkers = enemyMarkers.filter(func(m): return m["z"] >= back)

func _editor_chunk(stage_index: int):
	if editorPack == null:
		return null
	if stage_index < 0 or stage_index >= editorPack["levels"].size():
		return {"gates": [], "obstacles": [], "powerups": [], "magnets": [], "finishes": []}
	# base EXPLICITE (somme des longueurs des niveaux précédents) → niveaux de longueur variable
	var c: Dictionary = EditorLevel.level_to_chunk(editorPack["levels"][stage_index], stage_index, world.dims(), editor_level_base(stage_index))
	if stage_index == editorPack["levels"].size() - 1 and not _editor_pack_has_explicit_finish():
		var z := editor_level_base(stage_index) + maxf(1200.0, editor_level_span(stage_index) - 650.0)
		c["finishes"] = [{"z": z, "fallback": true}]
	return c

func _editor_pack_has_explicit_finish() -> bool:
	if editorPack == null:
		return false
	for level in (editorPack["levels"] as Array):
		if typeof(level) != TYPE_DICTIONARY:
			continue
		var finishes = (level as Dictionary).get("finishes", [])
		if typeof(finishes) == TYPE_ARRAY and not finishes.is_empty():
			return true
	return false

## Régénère le champ avec les dimensions de monde COURANTES (changement d'orientation).
func rebuild_field() -> void:
	var chunk_idx := stage_index_at(playerZ) if editorPack != null else floori(playerZ / C.STAGE_SPAN)
	var z0 := editor_level_base(chunk_idx) if editorPack != null else float(chunk_idx) * C.STAGE_SPAN
	gates = gates.filter(func(g): return g["z"] < z0)
	obstacles = obstacles.filter(func(o): return o["z"] < z0)
	powerups = powerups.filter(func(p): return p["z"] < z0)
	magnets = magnets.filter(func(m): return m["z"] < z0)
	_genTo = chunk_idx
	ensure_field()

## ÉDITEUR LIVE : régénère TOUT le pack (tous les niveaux) en z absolu, SANS purge derrière.
## Contrairement à ensure_field (streaming avant + cull), tout le pack reste présent en permanence
## → on peut scruber playerZ librement en avant/arrière dans le couloir (mode construction 3D).
## Aucun effet sur la campagne procédurale (appelé uniquement quand editorPack != null).
func editor_rebuild() -> void:
	gates.clear()
	obstacles.clear()
	powerups.clear()
	magnets.clear()
	finishes.clear()
	enemyMarkers.clear()
	if editorPack == null:
		_genTo = 0
		ensure_field()
		return
	var n := int(editorPack["levels"].size())
	for i in range(n):
		var c = _editor_chunk(i)
		if c == null:
			continue
		gates.append_array(c["gates"])
		obstacles.append_array(c["obstacles"])
		powerups.append_array(c["powerups"])
		magnets.append_array(c["magnets"])
		finishes.append_array(c.get("finishes", []))
	_genTo = n

## Longueur totale (z) du pack éditeur = borne de scrub du curseur de construction.
func editor_span() -> float:
	if editorPack == null:
		return C.STAGE_SPAN
	return maxf(C.STAGE_SPAN, editor_level_base(editorPack["levels"].size()))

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
	var start_idx := stage_index_at(maxf(0.0, startZ - CULL_BEHIND)) if editorPack != null else int(max(0, floori((startZ - CULL_BEHIND) / C.STAGE_SPAN)))
	var prev_stage := stage_index_at(startZ) + 1 if editorPack != null else floori(startZ / C.STAGE_SPAN) + 1
	return {
		"lives": C.START_LIVES, "score": 0, "scoreF": 0.0, "playerZ": startZ,
		"stageTime": C.stage_time_budget(prev_stage),
		"balls": [b], "glue": false, "glueTtl": 0.0, "volleys": 0, "wallsBroken": 0, "combo": 0, "comboTimer": 0.0,
		"twinActive": false, "twinTtl": 0.0, "twinX": 0.0, "twinY": 0.0, "twinHW": _base_paddle_hw(), "twinHH": _base_paddle_hh(),
		"paddleHW": _base_paddle_hw(), "paddleHH": _base_paddle_hh(),
		"gates": [], "obstacles": [], "powerups": [], "magnets": [],
		"enemyMarkers": [], "fieldTick": 0,
		"genTo": start_idx,
		"prevStage": prev_stage,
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

static func campaign_stage_recovery(completed_stage: int) -> int:
	if completed_stage <= 0:
		return 0
	if completed_stage <= 10:
		return 2
	if completed_stage <= 20:
		return 1
	return 0

## Récompense une VALIDATION, jamais un simple stage atteint. Les vies bonus ramassées
## au-delà de START_LIVES ne sont jamais supprimées.
func _apply_campaign_recovery(completed_stage: int) -> Dictionary:
	var chapter_complete := completed_stage > 0 and completed_stage % 4 == 0
	if not campaignRecovery:
		return {"gain": 0, "chapter": false}
	var before := lives
	var recovery := campaign_stage_recovery(completed_stage)
	if recovery > 0 and lives < C.START_LIVES:
		lives = mini(C.START_LIVES, lives + recovery)
	if chapter_complete:
		lives = maxi(lives, C.START_LIVES)
	return {"gain": maxi(0, lives - before), "chapter": chapter_complete}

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
		_collide_field(b)
		_contain_in_volumes(b)   # volumes éditeur (cube profond / mur épais) : pas d'entrée latérale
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
		var recovery := _apply_campaign_recovery(st - 1)
		var recovery_gain := int(recovery.get("gain", 0))
		var chapter_complete := bool(recovery.get("chapter", false))
		if chapter_complete or recovery_gain > 0:
			_emit("chapter_recovery" if chapter_complete else "stage_recovery", 0.0, 0.0, 0.0, 0.0, recovery_gain)
		if editorPack != null and st > editorPack["levels"].size():
			status = "win"
			_emit("win", 0.0, 0.0, 0.0, 0.0)
			return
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
				_remove_obstacle_ref(boss)
				_bossStuckT = 0.0
		else:
			_bossStuckT = 0.0
	else:
		_bossStuckT = 0.0
	# MUR DE BRIQUES : le gate brickWall est un MARQUEUR logique, pas un vrai mur rendu/collision.
	# Les briques portent seules le blocage ; le marqueur se clear quand une balle a franchi le plan.
	# Les gates normales/multi ne sont clearées que dans _collide_field, au moment exact où la balle passe
	# dans l'ouverture. Ici on ne garde que le marqueur brickWall, dont les briques portent la collision.
	for w in gates:
		if w.get("cleared") or w.get("bossWall") or w.get("brickWall") == null:
			continue
		for b in balls:
			if not b.stuck and b.z >= w["z"]:
				w["cleared"] = true
				break
	var wallZ := INF
	var capMargin := float(C.GATE_MARGIN)
	for w in gates:
		if w.get("bossWall") or w.get("brickWall") != null or w["z"] <= playerZ or w["z"] - playerZ > C.DRAW_DISTANCE:
			continue
		if w.get("cleared"):
			# LA « TRICHE » (David) se jouait ici : mur franchi = avance libérée SANS CONDITION → le
			# couloir passait le plan pendant que la balle rebondissait encore DEVANT, et le clamp de
			# rebond la TÉLÉPORTAIT à travers le plein (corrigé aussi dans _rebound_from_plane : une
			# balle écrasée est PERDUE, jamais téléportée). Ici : on ne traverse pas un mur franchi
			# tant qu'une balle COLLÉE (pas encore relancée) est de ce côté — sinon elle passerait
			# le plein en riant, collée à la raquette. Une balle LIBRE devant = à toi de ne pas
			# l'écraser (tu la perds, honnêtement) — le bot re-vise le trou sans bloquer le couloir.
			var glued_near := false
			var wfar: float = float(w["z"]) + maxf(0.0, float(w.get("thick", 0.0)))
			for b in balls:
				if b.stuck and b.z < wfar + C.BALL_R:
					glued_near = true
					break
			if not glued_near:
				continue
		if w["z"] < wallZ:
			wallZ = w["z"]
	# ANTI-TRICHE (David, DÉFINITIF) : le couloir ne DÉPASSE JAMAIS un obstacle plein non cassé tant qu'AUCUNE
	# balle n'a franchi sa PROFONDEUR (passé son plan côté LOIN, z > oz+BALL_R). Peu importe la position X/Y de
	# la balle : tant que rien n'est passé, cap DUR. La balle ne peut donc ni traverser (CCD), ni être « traînée »
	# à travers par l'avance du couloir (c'était ça la triche : l'ancien cap lâchait dès que la balle sortait de
	# l'empreinte). Filet STUCK_DEATH_S si ça reste bloqué (perte de vie honnête, jamais de skip).
	var obZ := INF
	for o in obstacles:
		if o.get("broken") or o.get("boss") != null:
			continue
		var ospan := _obs_z_span(o)   # étendue Z réelle (volume PIVOTÉ inclus)
		var oz3: float = ospan.x
		if oz3 <= playerZ or oz3 - playerZ > C.DRAW_DISTANCE or oz3 >= obZ:
			continue
		if not Level.obstacle_active(o, time):
			continue
		var far3: float = ospan.y   # face ARRIÈRE du volume (cube profond / OBB incliné)
		# TOUTES les balles doivent être passées (collées incluses) : une balle encore devant + avance
		# = écrasement contre le volume → même téléportation que les murs. Une seule règle : on ne
		# traverse RIEN tant qu'une balle est de ce côté.
		var passed := true
		for b in balls:
			if b.z <= far3 + C.BALL_R:
				passed = false
				break
		if not passed:
			obZ = oz3
	if obZ < wallZ:
		wallZ = obZ
		capMargin = float(C.GATE_MARGIN)
	if wallZ != INF:
		var capZ := wallZ - capMargin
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
	# OBSTACLES DÉPASSÉS : dès que le couloir a franchi le plan d'un obstacle (ce qui, grâce au cap anti-triche,
	# n'arrive QUE si une balle l'avait déjà franchi), il est DERRIÈRE le joueur → on le RETIRE. Ainsi une balle
	# qui rebondit ne peut plus se retrouver « coincée » sur un obstacle situé derrière le joueur (fin de la triche).
	if not obstacles.is_empty():
		obstacles = obstacles.filter(func(o): return o.get("boss") != null or _obs_z_span(o).y > playerZ)
	_scoreF += maxf(0.0, playerZ - before)
	var pts := floori(_scoreF)
	if pts > 0:
		score += pts
		_scoreF -= pts
	# LIGNE D'ARRIVÉE (éditeur) : le couloir qui atteint son plan = campagne GAGNÉE.
	if status == "playing" and not finishes.is_empty():
		for fn in finishes:
			if playerZ >= float(fn["z"]):
				status = "win"
				_emit("win", 0.0, 0.0, 0.0, 0.0)
				break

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

func _collide_field(b) -> void:
	var hits: Array = []
	for g in gates:
		var gh = _gate_hit_candidate(b, g)
		if gh != null:
			hits.append(gh)
	for o in obstacles:
		var oh = _obstacle_hit_candidate(b, o)
		if oh != null:
			hits.append(oh)
	if hits.is_empty():
		return
	hits.sort_custom(func(a, c): return _collision_hit_less(a, c))
	for hit in hits:
		if hit["type"] == "gate":
			if _resolve_gate_hit(b, hit):
				return
		elif _resolve_obstacle_hit(b, hit):
			return

## CONTENTION LATÉRALE dans les VOLUMES (éditeur) : la CCD ne couvre que les faces avant/arrière ;
## ici on interdit d'entrer/rester DANS un volume par le CÔTÉ. Cube profond → la balle est repoussée
## hors de l'empreinte (rebond latéral). Mur épais → dans le tunnel d'une ouverture, la balle reste
## DANS l'ouverture (parois du tunnel). Procédural : d/thick absents → boucle sautée (golden-safe).
## Étendue Z MONDE d'un obstacle (pivoté ou non) : sert au cap d'avance et au retrait — un volume
## incliné déborde de [z, z+d]. Non-pivoté → (z, z+d) exact (chemins procéduraux inchangés).
func _obs_z_span(o: Dictionary) -> Vector2:
	var od: float = maxf(0.0, float(o.get("d", 0.0)))
	var oz: float = float(o["z"])
	var rx: float = float(o.get("rx", 0.0))
	var ry: float = float(o.get("ry", 0.0))
	if rx == 0.0 and ry == 0.0:
		return Vector2(oz, oz + od)
	var B := Level.rot_basis(rx, ry, float(o.get("angle", 0.0)))
	var hd: float = maxf(10.0, od) * 0.5
	var cz: float = oz + hd
	var ze: float = absf(B.x.z) * float(o["w"]) * 0.5 + absf(B.y.z) * float(o["h"]) * 0.5 + absf(B.z.z) * hd
	return Vector2(cz - ze, cz + ze)

## COLLISION OBB (objets pivotés 3 axes de l'éditeur) : test et poussée dans le repère LOCAL de la
## boîte (base orthonormale → inverse = transposée), rebond = réflexion de la vitesse sur la normale
## MONDE de la face la moins enfoncée. Étanche par construction : la balle parcourt < BALL_R par tick,
## elle ne peut pas sauter par-dessus la coque élargie de +BALL_R.
func _contain_in_obb(b, o: Dictionary, od: float) -> void:
	if not Level.obstacle_active(o, time):
		return
	var hd: float = maxf(10.0, od) * 0.5 + C.BALL_R
	var hw: float = float(o["w"]) * 0.5 + C.BALL_R
	var hh: float = float(o["h"]) * 0.5 + C.BALL_R
	var c = {"x": paddle.x, "y": o["y"]} if o.get("track") else Level.obstacle_center(o, time)
	var cz: float = float(o["z"]) + maxf(10.0, od) * 0.5
	var dx: float = b.x - float(c["x"])
	var dy: float = b.y - float(c["y"])
	var dzc: float = b.z - cz
	if dx * dx + dy * dy + dzc * dzc > hw * hw + hh * hh + hd * hd:
		return   # broad phase : hors sphère englobante
	var B := Level.rot_basis(float(o.get("rx", 0.0)), float(o.get("ry", 0.0)), float(o.get("angle", 0.0)))
	var lp: Vector3 = B.transposed() * Vector3(dx, dy, dzc)
	var shape := String(o.get("shape", "box"))
	var nl := Vector3.ZERO   # normale LOCALE de sortie (remplie par le test de forme)
	if shape == "sphere":
		# ELLIPSOÏDE (demi-axes hw/hh/hd déjà élargis de BALL_R) : test/poussée en espace NORMALISÉ.
		var u := Vector3(lp.x / hw, lp.y / hh, lp.z / hd)
		var ul := u.length()
		if ul >= 1.0 or ul < 0.0001:
			return
		lp = lp / ul   # ressort radialement SUR la coquille
		nl = Vector3(u.x / hw, u.y / hh, u.z / hd).normalized()   # gradient = vraie normale
	elif shape == "cylinder" or shape == "cone" or shape == "pyramid":
		if absf(lp.z) >= hd:
			return
		# rayon local à cette profondeur : plein pour le cylindre, effilé vers -z (pointe) pour cône/pyramide
		var kf := 1.0
		if shape != "cylinder":
			kf = clampf((lp.z + hd) / (2.0 * hd), 0.06, 1.0)
		var rw := hw * kf
		var rh := hh * kf
		var inside_side := false
		if shape == "pyramid":
			inside_side = absf(lp.x) < rw and absf(lp.y) < rh
		else:
			inside_side = (lp.x / rw) * (lp.x / rw) + (lp.y / rh) * (lp.y / rh) < 1.0
		if not inside_side:
			return
		# sortie par le CAP z (face la moins enfoncée) ou par le FLANC
		var pen_cap: float = hd - absf(lp.z)
		var pen_side: float
		if shape == "pyramid":
			pen_side = minf(rw - absf(lp.x), rh - absf(lp.y))
		else:
			var rr := sqrt((lp.x / rw) * (lp.x / rw) + (lp.y / rh) * (lp.y / rh))
			pen_side = (1.0 - rr) * minf(rw, rh)
		if pen_cap < pen_side:
			var sz: float = 1.0 if lp.z >= 0.0 else -1.0
			lp.z = sz * hd
			nl = Vector3(0.0, 0.0, sz)
		elif shape == "pyramid":
			if rw - absf(lp.x) <= rh - absf(lp.y):
				var sx: float = 1.0 if lp.x >= 0.0 else -1.0
				lp.x = sx * rw
				nl = Vector3(sx, 0.0, 0.0)
			else:
				var sy: float = 1.0 if lp.y >= 0.0 else -1.0
				lp.y = sy * rh
				nl = Vector3(0.0, sy, 0.0)
		else:
			var rr2 := maxf(0.0001, sqrt((lp.x / rw) * (lp.x / rw) + (lp.y / rh) * (lp.y / rh)))
			lp.x /= rr2
			lp.y /= rr2
			nl = Vector3(lp.x / (rw * rw), lp.y / (rh * rh), 0.0).normalized()
	else:
		# BOÎTE (OBB) : face la MOINS enfoncée → poussée dehors par là
		if absf(lp.x) >= hw or absf(lp.y) >= hh or absf(lp.z) >= hd:
			return
		var penx: float = hw - absf(lp.x)
		var peny: float = hh - absf(lp.y)
		var penz: float = hd - absf(lp.z)
		var ax := 0
		var lim := hw
		if peny < penx and peny <= penz:
			ax = 1; lim = hh
		elif penz < penx and penz < peny:
			ax = 2; lim = hd
		var sgn: float = 1.0 if lp[ax] >= 0.0 else -1.0
		lp[ax] = sgn * lim
		nl[ax] = sgn
	var wp: Vector3 = B * lp
	b.x = clampf(float(c["x"]) + wp.x, -C.HALF_W + C.BALL_R, C.HALF_W - C.BALL_R)
	b.y = clampf(float(c["y"]) + wp.y, -C.HALF_H + C.BALL_R, C.HALF_H - C.BALL_R)
	b.z = maxf(cz + wp.z, playerZ + 1.0)   # jamais derrière le plan joueur
	var nrm: Vector3 = B * nl
	var v := Vector3(b.vx, b.vy, b.vz)
	var vn := v.dot(nrm)
	if vn < 0.0:
		v -= 2.0 * vn * nrm   # réflexion sur la face inclinée (|v| conservé)
		# CASSABLE pivoté : chaque impact réel entame les PV (même règle que le chemin plan)
		if o.get("hp") != null:
			o["hp"] = int(o["hp"]) - 1
			o["flashAt"] = time
			if int(o["hp"]) <= 0:
				_break_obstacle(o, b, {"x": b.x, "y": b.y, "z": b.z - playerZ}, true)
	b.vx = clampf(v.x, -C.MAX_SIDE_V, C.MAX_SIDE_V)
	b.vy = clampf(v.y, -C.MAX_SIDE_V, C.MAX_SIDE_V)
	b.vz = v.z
	if absf(b.vz) < 300.0:
		# garde anti-« rampe » : sur une face très inclinée la balle repart franchement en z,
		# du côté où pointe la normale (sinon elle glisse le long du volume sans avancer).
		if absf(nrm.z) > 0.001:
			b.vz = 300.0 * (1.0 if nrm.z > 0.0 else -1.0)
		elif b.vz == 0.0:
			b.vz = -300.0
		else:
			b.vz = 300.0 * signf(b.vz)
	if vn < 0.0:
		_emit("obstacle", float(o["z"]) - playerZ, _sp(b), b.x, b.y)

func _contain_in_volumes(b) -> void:
	for o in obstacles:
		var od: float = float(o.get("d", 0.0))
		if o.get("broken") or o.get("boss") != null:
			continue
		if _uses_shape_collision(o):
			_contain_in_obb(b, o, od)   # volume pivoté/formé : collision locale complète (seul chemin)
			continue
		if od <= 0.0:
			continue
		var oz: float = float(o["z"])
		if b.z <= oz + 1.0 or b.z >= oz + od - 1.0:
			continue
		if not Level.obstacle_active(o, time):
			continue
		var c = {"x": paddle.x, "y": o["y"]} if o.get("track") else Level.obstacle_center(o, time)
		var hw: float = float(o["w"]) / 2.0 + C.BALL_R
		var hh: float = float(o["h"]) / 2.0 + C.BALL_R
		var dx: float = b.x - float(c["x"])
		var dy: float = b.y - float(c["y"])
		if absf(dx) >= hw or absf(dy) >= hh:
			continue
		var px: float = hw - absf(dx)   # pousse DEHORS par l'axe le moins enfoncé
		var py: float = hh - absf(dy)
		var sx: float = 1.0 if dx >= 0.0 else -1.0
		var sy: float = 1.0 if dy >= 0.0 else -1.0
		if px <= py:
			b.x = float(c["x"]) + sx * hw
			b.vx = absf(b.vx) * sx
		else:
			b.y = float(c["y"]) + sy * hh
			b.vy = absf(b.vy) * sy
		_emit("obstacle", oz - playerZ, _sp(b), b.x, b.y)
	for g in gates:
		var gt: float = float(g.get("thick", 0.0))
		if gt <= 0.0 or g.get("broken") or g.get("brickWall") != null or g.get("bossWall") or g.get("kind") == "multi":
			continue
		var gz: float = float(g["z"])
		if b.z <= gz + 1.0 or b.z >= gz + gt - 1.0:
			continue
		var ops := Level.gate_openings(g, time, world.dims())
		if ops.is_empty():
			continue
		var best = null   # l'ouverture la plus proche = le tunnel emprunté
		var bestd := 1e18
		for op in ops:
			var ddx: float = maxf(0.0, absf(b.x - float(op["x"])) - float(op["hw"]))
			var ddy: float = maxf(0.0, absf(b.y - float(op["y"])) - float(op["hh"]))
			var dd: float = ddx * ddx + ddy * ddy
			if dd < bestd:
				bestd = dd
				best = op
		var bsh := String(best.get("shape", "rect"))
		if bsh != "rect" or float(best.get("rot", 0.0)) != 0.0:
			# TUNNEL d'une ouverture FORMÉE/PIVOTÉE : guidage par cercle inscrit CONSERVATEUR (jamais
			# dans le plein), centré au centre de passage (centroïde tourné pour le triangle).
			var pc: Vector2 = Level.opening_pass_center(best)
			var kf: float = 0.9 if bsh == "round" else (0.5 if bsh == "triangle" else 0.7)
			var rr: float = maxf(10.0, minf(float(best["hw"]), float(best["hh"])) * kf - C.BALL_R)
			var rx2: float = b.x - pc.x
			var ry2: float = b.y - pc.y
			var dl2: float = sqrt(rx2 * rx2 + ry2 * ry2)
			if dl2 > rr:
				b.x = pc.x + rx2 / dl2 * rr
				b.y = pc.y + ry2 / dl2 * rr
				if absf(rx2) > 0.1:
					b.vx = -absf(b.vx) * signf(rx2)
				if absf(ry2) > 0.1:
					b.vy = -absf(b.vy) * signf(ry2)
				_emit("gate", gz - playerZ, _sp(b), b.x, b.y, 0, Level.mat_of(gz))
			continue
		var lx: float = maxf(10.0, float(best["hw"]) - C.BALL_R)
		var ly: float = maxf(10.0, float(best["hh"]) - C.BALL_R)
		var ox: float = b.x - float(best["x"])
		var oy: float = b.y - float(best["y"])
		if absf(ox) > lx:
			b.x = float(best["x"]) + signf(ox) * lx
			b.vx = -absf(b.vx) * signf(ox)   # renvoi vers le centre du tunnel
			_emit("gate", gz - playerZ, _sp(b), b.x, b.y, 0, Level.mat_of(gz))
		if absf(oy) > ly:
			b.y = float(best["y"]) + signf(oy) * ly
			b.vy = -absf(b.vy) * signf(oy)

func _collision_hit_less(a: Dictionary, c: Dictionary) -> bool:
	var ta: float = float(a["t"])
	var tc: float = float(c["t"])
	if absf(ta - tc) > 0.0001:
		return ta < tc
	if a["type"] != c["type"]:
		return a["type"] == "obstacle"
	return float(a.get("z", 0.0)) < float(c.get("z", 0.0))

func _gate_hit_candidate(b, g):
	if g.get("brickWall") != null:
		return null
	if g.get("broken"):
		return null   # mur cassable DÉTRUIT : ne collisionne plus (sinon rebond sur un mur invisible + re-score en PV négatifs)
	var gz: float = float(g["z"])
	# MUR ÉPAIS (éditeur) : le slab a une face AVANT (gz) et une face ARRIÈRE (gz+thick). On collisionne
	# la face du côté d'où VIENT la balle (sinon un rebond arrière la posait DANS l'épaisseur → « traverse »).
	# Procédural : thick absent → 0 → identique à avant (golden-safe).
	var gthick: float = maxf(0.0, float(g.get("thick", 0.0)))
	var gfar: float = gz + gthick
	# CONTACT SUR LA SURFACE de la balle (± BALL_R), pas sur son centre : sinon la boule s'enfonce
	# visiblement de tout son rayon dans le mur à chaque rebond (« elle traverse », flagrant à R=40).
	var from_front: bool = b.prevZ <= (gz + gfar) * 0.5
	var gplane: float = (gz - C.BALL_R) if from_front else (gfar + C.BALL_R)
	if (b.z < gz - COLLIDE_BROAD or b.z > gfar + COLLIDE_BROAD) and (b.prevZ < gz - COLLIDE_BROAD or b.prevZ > gfar + COLLIDE_BROAD):
		return null
	var st: float = _swept_t(b.prevZ, b.z, gplane)
	if st < 0.0:
		# bille DÉJÀ dans la bande de contact (entre plan de contact et face) et qui va VERS le mur
		# → contact immédiat (sinon elle finirait dans/à travers le plein : cas mur très proche du départ).
		if from_front and b.prevZ > gplane and b.prevZ <= gfar and b.z >= b.prevZ:
			st = 0.0
		elif not from_front and b.prevZ < gplane and b.prevZ >= gz and b.z <= b.prevZ:
			st = 0.0
		else:
			return null
	var hit_time: float = maxf(0.0, time - (1.0 - st) * C.FIXED_DT)
	var hx: float = b._prevX + (b.x - b._prevX) * st
	var hy: float = b._prevY + (b.y - b._prevY) * st
	# DÉCISION trou/plein AU PLAN DU MUR (pas au plan de contact 40 plus tôt) : une balle qui converge
	# en diagonale vers le trou doit passer. Extrapolation linéaire dans le sous-pas si besoin (tw>1).
	var wface: float = gz if from_front else gfar
	var tw: float = _swept_t(b.prevZ, b.z, wface)
	if tw < 0.0:
		var dz: float = b.z - b.prevZ
		tw = clampf((wface - b.prevZ) / dz, 0.0, 4.0) if absf(dz) > 0.0001 else st
	var px: float = b._prevX + (b.x - b._prevX) * tw
	var py: float = b._prevY + (b.y - b._prevY) * tw
	var pass_time: float = maxf(0.0, time - (1.0 - minf(tw, 1.0)) * C.FIXED_DT)
	var blocks := true
	if g.get("kind") == "multi":
		blocks = Level.gate_multi_blocks_ball(g, px, py, Level.tick_of(pass_time), C.BALL_R, world.dims())
	else:
		# passe si la balle est dans N'IMPORTE QUELLE ouverture (mur multi-ouvertures) ; legacy = 1 ouverture.
		var passes := false
		for op in Level.gate_openings(g, pass_time, world.dims()):
			# FORME de l'ouverture incluse (rect/rond/triangle/losange) — même test que lint/aperçu
			if Level.opening_admits(op, px, py, C.BALL_R):
				passes = true
				break
		blocks = not passes
	return {
		"type": "gate",
		"ref": g,
		"t": st,
		"z": gplane,   # face réellement touchée (avant OU arrière du slab) → rebond posé du BON côté
		"x": hx,
		"y": hy,
		"time": hit_time,
		"blocks": blocks,
		"forward": _hit_forward(b, gplane),
	}

func _resolve_gate_hit(b, hit: Dictionary) -> bool:
	var g: Dictionary = hit["ref"]
	if gates.find(g) == -1:
		return false
	var gz: float = float(hit["z"])
	var hx: float = float(hit["x"])
	var hy: float = float(hit["y"])
	var forward: bool = bool(hit["forward"])
	if not bool(hit["blocks"]):
		if forward and not g.get("cleared"):
			g["cleared"] = true
			combo += 1
			comboTimer = 3.0
			var gained: int = C.POINTS_VOLLEY * min(combo, 20)
			score += _gain(gained)
			_emit("cleared", gz - playerZ, _sp(b), hx, hy, gained)
		return false
	# MUR CASSABLE : la balle qui frappe le PLEIN entame ses PV ; à 0 le mur est DÉTRUIT (ne bloque plus).
	if g.get("cassable") and g.get("hp") != null:
		g["hp"] = int(g["hp"]) - 1
		g["flashAt"] = time
		if int(g["hp"]) <= 0:
			g["cleared"] = true
			g["broken"] = true
			combo += 1
			comboTimer = 3.0
			var gained: int = C.POINTS_VOLLEY * min(combo, 20)
			score += _gain(gained)
			_emit("break", gz - playerZ, _sp(b), hx, hy, gained)
			_rebound_from_plane(b, gz, forward, false)
			return true
		_rebound_from_plane(b, gz, forward, true)
		_emit("gate", gz - playerZ, _sp(b), hx, hy, 0, Level.mat_of(gz))
		return true
	_rebound_from_plane(b, gz, forward, true)
	g["flashAt"] = time
	_emit("gate", gz - playerZ, _sp(b), hx, hy, 0, Level.mat_of(gz))
	return true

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
		if m.has("x"):
			# AIMANT LIBRE (éditeur) : attire vers SON POINT (x,y). Les aimants procéduraux (side
			# seul, sans clé x) gardent l'attraction par paroi → golden/détecteurs intacts.
			var ddx: float = float(m["x"]) - b.x
			var ddy: float = float(m["y"]) - b.y
			var dl: float = sqrt(ddx * ddx + ddy * ddy)
			if dl > 1.0:
				b.vx += k * ddx / dl
				b.vy += k * ddy / dl
		elif m["side"] == 0:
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

## Point (dx,dy) relatif au centre dans un rectangle TOURNÉ (demi-tailles hw/hh, rotation ca=cos/sa=sin) ?
func _pt_in_rot(dx: float, dy: float, hw: float, hh: float, ca: float, sa: float) -> bool:
	var lx: float = dx * ca + dy * sa
	var ly: float = -dx * sa + dy * ca
	return absf(lx) <= hw and absf(ly) <= hh

## Cet obstacle passe-t-il par la collision VOLUME (OBB/forme, repère local) plutôt que plan-z ?
## Pivoté (rx/ry), forme non-boîte (sphère/cône/…), ou cube roulé (angle) : le plan-z mentirait.
func _uses_shape_collision(o: Dictionary) -> bool:
	if float(o.get("rx", 0.0)) != 0.0 or float(o.get("ry", 0.0)) != 0.0:
		return true
	if String(o.get("shape", "box")) != "box":
		return true
	return bool(o.get("cube", false)) and float(o.get("angle", 0.0)) != 0.0

func _obstacle_hit_candidate(b, o):
	if o.get("broken"):
		return null
	# OBJET À VOLUME (pivoté / forme 3D / cube roulé, éditeur) : la collision plan-z ne s'applique
	# pas — TOUT passe par le containment (_contain_in_obb : poussée + rebond sur la vraie normale).
	if _uses_shape_collision(o):
		return null
	var oz: float = float(o["z"])
	# CUBE PROFOND (éditeur) : volume [oz, oz+d]. Collision sur la face du côté d'où vient la balle
	# (avant si elle arrive de devant, arrière si elle revient) → plus de rebond posé DANS le volume.
	# Procédural : d absent → 0 → plan unique, identique à avant (golden-safe).
	var od: float = maxf(0.0, float(o.get("d", 0.0)))
	var ofar: float = oz + od
	# CONTACT SUR LA SURFACE de la balle (± BALL_R) : la boule ne s'enfonce plus visiblement dans le bloc.
	var o_from_front: bool = b.prevZ <= (oz + ofar) * 0.5
	var oplane: float = (oz - C.BALL_R) if o_from_front else (ofar + C.BALL_R)
	if (b.z < oz - COLLIDE_BROAD or b.z > ofar + COLLIDE_BROAD) and (b.prevZ < oz - COLLIDE_BROAD or b.prevZ > ofar + COLLIDE_BROAD):
		return null
	var st: float = _swept_t(b.prevZ, b.z, oplane)
	if st < 0.0:
		# bille DÉJÀ dans la bande de contact et qui va VERS le bloc → contact immédiat (cf. mur).
		if o_from_front and b.prevZ > oplane and b.prevZ <= ofar and b.z >= b.prevZ:
			st = 0.0
		elif not o_from_front and b.prevZ < oplane and b.prevZ >= oz and b.z <= b.prevZ:
			st = 0.0
		else:
			return null
	var hit_time: float = maxf(0.0, time - (1.0 - st) * C.FIXED_DT)
	if not Level.obstacle_active(o, hit_time):
		return null
	var c := {"x": paddle.x, "y": o["y"]} if o.get("track") else Level.obstacle_center(o, hit_time)
	# EMPREINTE évaluée au PLAN DE LA FACE (pas au contact 40 plus tôt) : une balle en diagonale qui
	# frôlerait le bloc au contact mais le manque à la face ne doit PAS rebondir (et inversement).
	var oface: float = oz if o_from_front else ofar
	var otw: float = _swept_t(b.prevZ, b.z, oface)
	if otw < 0.0:
		var odz: float = b.z - b.prevZ
		otw = clampf((oface - b.prevZ) / odz, 0.0, 4.0) if absf(odz) > 0.0001 else st
	var hitX: float = b._prevX + (b.x - b._prevX) * otw
	var hitY: float = b._prevY + (b.y - b._prevY) * otw
	var hw: float = float(o["w"]) / 2.0 + C.BALL_R + COLLISION_SLOP
	var hh: float = float(o["h"]) / 2.0 + C.BALL_R + COLLISION_SLOP
	var cx: float = float(c["x"])
	var cy: float = float(c["y"])
	# CONTENANCE (éventuellement TOURNÉE) : angle=0 pour les obstacles procéduraux → test axis-aligné identique.
	var ang: float = deg_to_rad(float(o.get("angle", 0.0)))
	var ca: float = cos(ang)
	var sa: float = sin(ang)
	if not _pt_in_rot(hitX - cx, hitY - cy, hw, hh, ca, sa):
		if not _pt_in_rot(b.x - cx, b.y - cy, hw, hh, ca, sa):
			return null
		hitX = b.x
		hitY = b.y
		st = 1.0
	return {
		"type": "obstacle",
		"ref": o,
		"t": st,
		"z": oplane,   # face réellement touchée (avant OU arrière du volume)
		"x": hitX,
		"y": hitY,
		"cx": cx,
		"cy": cy,
		"time": hit_time,
		"forward": _hit_forward(b, oplane),
	}

func _resolve_obstacle_hit(b, hit: Dictionary) -> bool:
	var o: Dictionary = hit["ref"]
	if obstacles.find(o) == -1 or o.get("broken"):
		return false
	var oz: float = float(hit["z"])
	var hx: float = float(hit["x"])
	var hy: float = float(hit["y"])
	var forward: bool = bool(hit["forward"])
	if pierceT > 0.0 and o.get("boss") == null:
		_break_obstacle(o, b, hit, true)
		return false
	if o.get("hp") != null:
		o["hp"] -= 1
		if o["hp"] <= 0:
			var was_boss := o.get("boss") != null
			_break_obstacle(o, b, hit, false)
			if was_boss:
				return false
			_rebound_from_plane(b, oz, forward, false)
			return true
	if o.get("kind") == "bumper":
		var dx: float = hx - float(hit["cx"])
		var dy: float = hy - float(hit["cy"])
		var d: float = sqrt(dx * dx + dy * dy)
		if d == 0.0:
			d = 1.0
		b.vx = (dx / d) * 600.0
		b.vy = (dy / d) * 600.0
		b.vz = _cap_ball_speed((-1.0 if forward else 1.0) * (absf(b.vz) * 1.12 + 150.0))
		b.z = (oz - 1.0) if forward else (oz + 1.0)
		score += 50
		_emit("obstacle", oz - playerZ, _sp(b), hx, hy)
		return true
	_rebound_from_plane(b, oz, forward, true)
	_emit("electric" if o.get("electric") else "obstacle", oz - playerZ, _sp(b), hx, hy, 0, Level.mat_of(oz))
	return true

func _break_obstacle(o: Dictionary, b, hit: Dictionary, combo_for_plain: bool) -> void:
	if o.get("broken"):
		return
	o["broken"] = true
	wallsBroken += 1
	if o.get("wallGroup") != null:
		_hit_brick_wall(o["wallGroup"])
	var gained := 0
	if o.get("boss") != null:
		gained = (5000 if o["boss"] == 6 else 1500) + stage() * 40
		score += _gain(gained)
		lives = int(min(99, lives + 1))
		_punch(0.08)
		_emit("break", float(o["z"]) - playerZ, _sp(b), float(hit["x"]), float(hit["y"]), gained)
		_emit("levelup", 0.0, 0.0, paddle.x, paddle.y)
		gates = gates.filter(func(g): return not (g.get("bossWall") and g["z"] > o["z"] and g["z"] - o["z"] < C.STAGE_SPAN))
	else:
		if o.get("kind") == "brick" or combo_for_plain:
			combo += 1
			comboTimer = 3.0
		gained = C.POINTS_BRICK * min(combo, 20) if o.get("kind") == "brick" else 100
		score += _gain(gained)
		if o.get("drops") != null:
			powerups.append(Level._pow({"z": o["z"], "x": o["x"], "y": o["y"], "kind": o["drops"], "taken": false}))
		_emit("break", float(o["z"]) - playerZ, _sp(b), float(hit["x"]), float(hit["y"]), gained)
	_remove_obstacle_ref(o)

func _rebound_from_plane(b, planeZ: float, forward: bool, proximity: bool) -> void:
	if forward:
		var speed: float = _prox_return(absf(b.vz), planeZ) if proximity else _cap_ball_speed(absf(b.vz))
		b.vz = -speed
		# Mur COLLÉ au plan joueur (écart <= BALL_R) : petite remontée anti « relance fantôme ».
		# MAIS jamais au-delà : si le couloir est PROFONDÉMENT derrière le plan (écrasement), la balle
		# reste devant le plein et sera PERDUE honnêtement — plus de téléportation à travers le mur.
		var zref: float = planeZ - 1.0
		if playerZ + 1.0 > zref and playerZ + 1.0 - zref <= C.BALL_R:
			zref = playerZ + 1.0
		b.z = zref
	else:
		b.vz = _cap_ball_speed(absf(b.vz))
		b.z = planeZ + 1.0

func _hit_forward(b, planeZ: float) -> bool:
	if b.prevZ < planeZ and b.z >= planeZ:
		return true
	if b.prevZ > planeZ and b.z <= planeZ:
		return false
	return b.vz > 0.0

func _remove_obstacle_ref(o: Dictionary) -> void:
	var idx := obstacles.find(o)
	if idx != -1:
		obstacles.remove_at(idx)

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
							b.vz = _cap_ball_speed(b.vz * 1.2)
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
