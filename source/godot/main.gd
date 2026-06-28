## main.gd — Intégration (étape 6) + renderer fonctionnel (étape 4) + input (étape 5).
## Relie le CŒUR vérifié (Game) à l'affichage perspective et aux entrées clavier/souris.
## Renderer FONCTIONNEL (pas le port 1:1 des 1526 l de renderer.ts — polish visuel = passe ultérieure).
## Commandes : souris = raquette · clic gauche maintenu = avancer · clic droit = vite · Espace = lancer
##             R = rejouer · P = pause · D = démo (bot) · flèches/ZQSD = raquette.
extends Node2D

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const InputState := preload("res://core/input_state.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const Persp := preload("res://render/projection.gd")
const Level := preload("res://core/level.gd")
const Progression := preload("res://core/progression.gd")
const Storage := preload("res://platform/storage.gd")
const AudioFx := preload("res://platform/audio.gd")
const Floors := preload("res://render/floors.gd")
const Fx := preload("res://render/fx.gd")
const Obs := preload("res://render/obstacles.gd")

var game: Game
var inp: InputState
var audio: AudioFx
var fx
var profile: Dictionary
var _prevStatus := ""
var demo := false
var _prev := {}            # fronts montants clavier
var _prevML := false       # front montant clic GAUCHE (pour lancer aussi à la souris)
var _vt := {}              # viewport courant
var _kbX := 0.0            # cible raquette au clavier (fallback sans souris)
var _kbY := 0.0
var _font: Font
var _worldPortrait := true # mode monde courant (portrait/wide) — resync sur changement d'écran (comme le web)
var _worldRatio := 0.0
var _padHitT := -10.0       # instant du dernier renvoi → squash & stretch de la raquette
var _boostT := 0.0          # intensité (rampe) de l'effet de BOOST (avance rapide) — warp hyperspace
# --- MULTITOUCH (mobile + écran tactile PC) : 1 tap=lancer / 1 maintenu=raquette / 2=avance / 3=boost ---
var _touches := {}
var _firstTouch := -1
var _dragFrom := Vector2.ZERO
var _dragPad := Vector2.ZERO
var _tapT := 0.0
var _tapMoved := 0.0
var _pendingTap := false
var _touchMode := false

func _ready() -> void:
	C.set_world_mode(true, 1.6)   # portrait (360×480) ; resize non géré ici
	profile = Storage.load_profile()   # profil persistant (user://) — toujours valide
	game = Game.new()
	game.set_seed("RICOCHEY")
	game.difficulty = int(profile.get("difficulty", 1))
	game.enableMultiWalls = true   # backlog David : murs multi-cartes (golden intact, RNG dérivé)
	game.enableEnemyPaddle = true  # backlog David : paddle ennemi temporaire
	game.status = "title"          # ÉCRAN TITRE au boot (David) — la partie démarre au lancer (menuStart)
	inp = InputState.new()
	audio = AudioFx.new()
	add_child(audio)
	audio.set_muted(bool(profile.get("muted", false)))                                   # réglage son persistant
	audio.set_material(String(Progression.BALL_SKINS[int(profile.get("ballSkin", 0))]["material"]))  # timbre raquette selon skin
	audio.set_music_mode(game.status)                                                    # musique = titre uniquement
	fx = Fx.new()
	_font = ThemeDB.fallback_font
	_setup_glow()  # BLOOM néon (post-process) — ce qui fait « claquer » le look web
	_prevStatus = game.status

## Bloom néon : WorldEnvironment avec glow additif sur les pixels brillants (HDR 2D activé dans project.godot).
func _setup_glow() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_CANVAS
	env.glow_enabled = true
	env.glow_normalized = true
	env.glow_intensity = 1.0
	env.glow_strength = 1.15
	env.glow_bloom = 0.18
	env.glow_blend_mode = Environment.GLOW_BLEND_MODE_SCREEN
	env.glow_hdr_threshold = 0.80
	for i in range(7):
		env.set_glow_level(i, 1.0 if i >= 1 and i <= 4 else 0.0)
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)

func _process(dt: float) -> void:
	var sz := get_viewport_rect().size
	var portrait := sz.y >= sz.x
	# MONDE ADAPTATIF (comme le web) : portrait 360×480, sinon WIDE (hauteur 260 + largeur = ratio écran).
	# Sans ça, le monde restait figé en portrait → ratio écrasé en plein écran (le « carnage »).
	var ratio := maxf(sz.x, sz.y) / maxf(1.0, minf(sz.x, sz.y))
	if portrait != _worldPortrait or absf(ratio - _worldRatio) > 0.01:
		C.set_world_mode(portrait, ratio)
		_worldPortrait = portrait
		_worldRatio = ratio
		game.rebuild_field()
	_vt = Persp.compute_viewport(sz.x, sz.y, portrait, Persp.HUD_BAND, Persp.HUD_BAND)
	_gather_input(dt)
	if (game.status == "title" or game.status == "intro") and inp.launch:
		inp.menuStart = 1   # lancer depuis le TITRE démarre la partie
	game.step(dt, inp)
	# audio : joue les événements émis par la sim ce frame.
	for ev in game.events:
		audio.play_event(ev)
		if ev["type"] == "paddle" or ev["type"] == "perfect":
			_padHitT = game.time  # déclenche le squash de la raquette
	# FX (particules/trail/popups/vignette) : ingère les events de ce frame puis avance les pools.
	fx.ingest(game, _vt)
	fx.update(dt)
	_boostT += ((1.0 if game.boostFx else 0.0) - _boostT) * minf(1.0, dt * (12.0 if game.boostFx else 6.0))
	# persistance : à la transition vers game-over (hors démo), enregistre la partie.
	if game.status == "gameover" and _prevStatus != "gameover" and not demo:
		Progression.apply_run(profile, {"score": game.score, "stageReached": game.stage(), "wallsBroken": game.wallsBroken})
		Storage.save_profile(profile)
	if game.status == "ready" and _prevStatus != "ready":
		inp.paddleX = 0.0
		inp.paddleY = 0.0
		_kbX = 0.0
		_kbY = 0.0
		_firstTouch = -1
		_dragPad = Vector2.ZERO
	if game.status != _prevStatus:
		audio.set_music_mode(game.status)   # musique titre uniquement : on (dé)clenche au changement d'état
	_prevStatus = game.status
	queue_redraw()

# ---------------------------------------------------------------- INPUT
func _just(code: int) -> bool:
	var down := Input.is_key_pressed(code)
	var was: bool = _prev.get(code, false)
	_prev[code] = down
	return down and not was

## Front montant du clic GAUCHE → permet de LANCER la balle à la souris (et pas que Espace).
func _just_ml() -> bool:
	var down := Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT)
	var was := _prevML
	_prevML = down
	return down and not was

func _input(event: InputEvent) -> void:
	if event is InputEventScreenTouch:
		if event.pressed:
			_touches[event.index] = event.position
			_touchMode = true
			if _firstTouch == -1:
				_firstTouch = event.index
				_dragFrom = event.position
				_dragPad = Vector2(inp.paddleX, inp.paddleY)
				_tapT = 0.0
				_tapMoved = 0.0
		else:
			_touches.erase(event.index)
			if event.index == _firstTouch:
				if _tapT < 0.25 and _tapMoved < 20.0:
					_pendingTap = true   # contact court + peu bougé = TAP = lancer
				_firstTouch = -1
	elif event is InputEventScreenDrag:
		if _touches.has(event.index):
			_touches[event.index] = event.position
		if event.index == _firstTouch:
			_tapMoved += event.relative.length()

func _gather_input(dt: float) -> void:
	if _just(KEY_D):
		demo = not demo
	if demo:
		DemoBot.demo_input(game, inp)
		if _just(KEY_R):
			inp.restart = true
		return
	if _firstTouch != -1:
		_tapT += dt
	var nt: int = _touches.size()
	if nt > 0:
		# === TACTILE === 1 doigt = raquette (drag RELATIF, pas de téléport) ; 2 = avance ; 3 = boost
		var vp := get_viewport_rect().size
		if _firstTouch != -1 and _touches.has(_firstTouch):
			var f: Vector2 = _touches[_firstTouch]
			inp.paddleX = clampf(_dragPad.x + (f.x - _dragFrom.x) / maxf(vp.x, 1.0) * 3.0, -1.0, 1.0)
			inp.paddleY = clampf(_dragPad.y + (f.y - _dragFrom.y) / maxf(vp.y, 1.0) * 3.0, -1.0, 1.0)
		var boost: bool = nt >= 3
		inp.advance = nt >= 2
		inp.advanceFast = boost
		inp.throttle = (C.FAST_FACTOR if boost else 1.0) if nt >= 2 else 0.0
		if _pendingTap:
			_pendingTap = false
			inp.launch = true
		return
	if _touchMode:
		# tactile relâché : on garde la raquette (pas de souris fantôme), pas d'avance ; tap résiduel = lancer
		inp.advance = false
		inp.advanceFast = false
		inp.throttle = 0.0
		if _pendingTap:
			_pendingTap = false
			inp.launch = true
		return
	# raquette : souris en priorité, sinon clavier.
	var limX := C.HALF_W - C.BALL_R
	var limY := C.HALF_H - C.BALL_R
	var m := get_local_mouse_position()
	var used_mouse := _vt.has("view")
	if used_mouse:
		inp.paddleX = clampf((m.x - _vt["cx"]) / (_vt["view"] * limX), -1.0, 1.0)
		inp.paddleY = clampf((m.y - _vt["cy"]) / (_vt["view"] * limY), -1.0, 1.0)
	# clavier (s'ajoute / fallback)
	var kx := (1.0 if Input.is_key_pressed(KEY_RIGHT) or Input.is_key_pressed(KEY_D) else 0.0) - (1.0 if Input.is_key_pressed(KEY_LEFT) or Input.is_key_pressed(KEY_A) else 0.0)
	var ky := (1.0 if Input.is_key_pressed(KEY_DOWN) or Input.is_key_pressed(KEY_S) else 0.0) - (1.0 if Input.is_key_pressed(KEY_UP) or Input.is_key_pressed(KEY_W) else 0.0)
	if kx != 0.0 or ky != 0.0:
		_kbX = clampf(_kbX + kx * dt * 2.5, -1.0, 1.0)
		_kbY = clampf(_kbY + ky * dt * 2.5, -1.0, 1.0)
		inp.paddleX = _kbX
		inp.paddleY = _kbY
	# avance (souris gauche / droite, ou flèche haut maintenue déjà gérée par raquette → utilise Maj)
	var fast := Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT) or Input.is_key_pressed(KEY_SHIFT)
	var go := Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT) or Input.is_key_pressed(KEY_ENTER)
	inp.throttle = (C.FAST_FACTOR if fast else 1.0) if go else 0.0
	inp.advance = go
	inp.advanceFast = fast and go
	if _just(KEY_SPACE) or _just_ml():
		inp.launch = true
	if _just(KEY_R):
		inp.restart = true
	if _just(KEY_P):
		inp.pauseToggle = true
	if _just(KEY_E) and (game.status == "title" or game.status == "intro"):
		game.endless = not game.endless   # bascule campagne finie / endless depuis le titre
	if _just(KEY_M):
		audio.set_muted(not audio.muted)
		profile["muted"] = audio.muted          # persiste le réglage son
		Storage.save_profile(profile)
	if _just(KEY_ESCAPE):
		inp.quit = true

# ---------------------------------------------------------------- RENDER
## Palette esprit 256 couleurs : teinte qui change tous les 4 niveaux, en boucle (fidèle Amiga).
func _cycle_color(accent := false) -> Color:
	var blok: int = (maxi(1, game.stage()) - 1) / 4
	var h: float = fmod(float(blok) * 0.137 + 0.58, 1.0)
	return Color.from_hsv(h, 0.45, 1.0) if accent else Color.from_hsv(h, 0.62, 0.78)

func _theme_color(i: int, accent := false) -> Color:
	var t: Vector3i = (C.ACCENTS if accent else C.THEMES)[i]
	return Color8(t.x, t.y, t.z)

## Couleur d'un power-up : vert/cyan = bonus, rouge/orange = malus (fast/fog/smaller).
func _powerup_color(kind) -> Color:
	match kind:
		"life": return Color(0.3, 1.0, 0.4)
		"bigger", "twin": return Color(0.4, 0.9, 1.0)
		"glue": return Color(0.9, 0.8, 0.3)
		"slow": return Color(0.5, 0.7, 1.0)
		"multi": return Color(0.6, 1.0, 0.7)
		"pierce": return Color(1.0, 0.6, 1.0)
		"shield": return Color(0.7, 0.9, 1.0)
		"x2": return Color(1.0, 0.9, 0.3)
		"fast": return Color(1.0, 0.4, 0.3)
		"fog": return Color(0.6, 0.5, 0.6)
		"smaller": return Color(1.0, 0.3, 0.4)
	return Color(0.5, 1.0, 0.6)

func _proj(x: float, y: float, zr: float) -> Dictionary:
	return Persp.project(x, y, zr, _vt)

# --- helpers de rendu portés de renderer.ts (fondation tunnel fidèle au web) ---
const RING_SPACING := 220.0
func _fade(zr: float) -> float:
	var t := clampf(1.0 - zr / C.DRAW_DISTANCE, 0.0, 1.0)
	return t * t
func _fogA(zr: float) -> float:
	return clampf((C.DRAW_DISTANCE - zr) / (C.DRAW_DISTANCE * 0.42), 0.0, 1.0)
func _shade(base: Color, k: float) -> Color:
	return Color(base.r * k, base.g * k, base.b * k)
## corner(sx,sy,zr) du web : projette un coin de la FRAME VISIBLE (±rhw/±rhh) → Vector2 écran.
func _pc(sx: float, sy: float, zr: float) -> Vector2:
	var p := Persp.project(sx * _vt["rhw"], sy * _vt["rhh"], zr, _vt)
	return Vector2(p["sx"], p["sy"])
## Quad à dégradé (proche éclairé → loin sombre) via couleurs par sommet.
func _gquad(a: Vector2, b: Vector2, c: Vector2, d: Vector2, cn: Color, cf: Color) -> void:
	draw_polygon(PackedVector2Array([a, b, c, d]), PackedColorArray([cn, cn, cf, cf]))

## TUNNEL (port de drawShell) : 4 parois en dégradé + anneaux de grille néon + arêtes longitudinales.
func _shell(base: Color, acc: Color) -> void:
	var far := C.DRAW_DISTANCE
	var ntl := _pc(-1, -1, 0.0); var ntr := _pc(1, -1, 0.0); var nbr := _pc(1, 1, 0.0); var nbl := _pc(-1, 1, 0.0)
	var ftl := _pc(-1, -1, far); var ftr := _pc(1, -1, far); var fbr := _pc(1, 1, far); var fbl := _pc(-1, 1, far)
	draw_colored_polygon(PackedVector2Array([ftl, ftr, fbr, fbl]), _shade(base, 0.05))  # cap du fond → plus de carré NOIR au point de fuite
	# PORTE D'ASCENSEUR claire au point de fuite (David) : 2 battants métalliques + joint central.
	var dtc := (ftl + ftr) * 0.5
	var dbc := (fbl + fbr) * 0.5
	var dL := _shade(base, 0.30)
	var dR := _shade(base, 0.24)
	draw_colored_polygon(PackedVector2Array([ftl, dtc, dbc, fbl]), Color(dL.r + 0.12, dL.g + 0.12, dL.b + 0.15))
	draw_colored_polygon(PackedVector2Array([dtc, ftr, fbr, dbc]), Color(dR.r + 0.10, dR.g + 0.10, dR.b + 0.13))
	draw_line(dtc, dbc, Color(0, 0, 0, 0.6), 2.0)                                    # joint central des battants
	draw_polyline(PackedVector2Array([ftl, ftr, fbr, fbl, ftl]), Color(0.82, 0.86, 0.96, 0.5), 1.5)  # cadre clair
	# PAROIS PLEINES couleur unie (sol/plafond plus FONCÉS) + léger assombrissement au loin = profondeur
	_gquad(ntl, ntr, ftr, ftl, _shade(base, 0.42), _shade(base, 0.10)) # plafond (foncé)
	_gquad(nbl, nbr, fbr, fbl, _shade(base, 0.34), _shade(base, 0.08)) # sol (plus foncé)
	_gquad(ntl, nbl, fbl, ftl, _shade(base, 0.72), _shade(base, 0.16)) # gauche (paroi claire)
	_gquad(ntr, nbr, fbr, ftr, _shade(base, 0.72), _shade(base, 0.16)) # droite
	# JONCTIONS BLANCHES (anneaux de segment) — comme l'original, pas de néon
	var z := RING_SPACING - fmod(game.playerZ, RING_SPACING)
	while z < far:
		if z >= 1.0:
			var ff := _fogA(z)
			var ring := PackedVector2Array([_pc(-1, -1, z), _pc(1, -1, z), _pc(1, 1, z), _pc(-1, 1, z), _pc(-1, -1, z)])
			draw_polyline(ring, Color(1, 1, 1, 0.55 * ff), 1.5)
		z += RING_SPACING
	# arêtes BLANCHES (4 coins, proche → loin)
	for pr in [[ntl, ftl], [ntr, ftr], [nbr, fbr], [nbl, fbl]]:
		draw_line(pr[0], pr[1], Color(1, 1, 1, 0.6), 1.5)

func _draw() -> void:
	if _vt.is_empty():
		return
	var g := game
	var pZ: float = g.playerZ
	var th := g.theme_index()
	var col := _cycle_color()
	var acc := _cycle_color(true)
	# fond teinté par l'ambiance lumineuse (dark/pulse/strobe/disco) du stage.
	var lm := g.light_mode()
	var bg := Color(0.02, 0.02, 0.06)
	if lm == "dark":
		bg = Color(0.01, 0.01, 0.03)
	elif lm == "pulse":
		var pu := 0.5 + 0.5 * sin(g.time * 3.0)
		bg = Color(0.02 + 0.05 * pu * col.r, 0.02 + 0.05 * pu * col.g, 0.06 + 0.05 * pu * col.b)
	elif lm == "strobe":
		bg = Color(0.10, 0.10, 0.14) if int(g.time * 12.0) % 2 == 0 else Color(0.01, 0.01, 0.02)
	elif lm == "disco":
		var dh := fmod(g.time * 0.3, 1.0)
		bg = Color.from_hsv(dh, 0.5, 0.10)
	draw_rect(Rect2(Vector2.ZERO, get_viewport_rect().size), bg, true)
	# SCREEN-SHAKE : on secoue le MONDE (pas le fond ni le HUD) — décalage fourni par les FX.
	draw_set_transform(fx.shake_offset(), 0.0, Vector2.ONE)

	# --- tunnel fidèle au web : 4 parois en dégradé + grille néon + arêtes (drawShell) ---
	_shell(col, acc)
	# --- sols thémés (disco/ice/inferno/casino/storm/void) ---
	Floors.draw(self, g, _vt)

	# --- murs (gates) : cadre plein translucide percé d'un trou ---
	for w in g.gates:
		var gzr: float = w["z"] - pZ
		if gzr < -40 or gzr > C.DRAW_DISTANCE:
			continue
		_draw_gate(w, maxf(gzr, 0.0), col)

	# --- obstacles (rendu fidèle : boss insecte / bumper / guillotine / éclair / brique / corner) ---
	for o in g.obstacles:
		if o.get("broken"):
			continue
		var ozr: float = o["z"] - pZ
		if ozr < 0 or ozr > C.DRAW_DISTANCE:
			continue
		if not Level.obstacle_active(o, g.time):
			continue
		var octr := {"x": g.paddle.x, "y": o["y"]} if o.get("track") else Level.obstacle_center(o, g.time)
		Obs.draw_obstacle(self, o, octr, ozr, _vt, col, acc, g.time)

	# --- power-ups (polyèdre filaire néon + label) ---
	for pw in g.powerups:
		if pw.get("taken"):
			continue
		var wzr: float = pw["z"] - pZ
		if wzr < 0 or wzr > C.DRAW_DISTANCE:
			continue
		Obs.draw_powerup(self, pw, wzr, _vt, _font)

	# --- aimants de bord (bobines + champ) ---
	for m in g.magnets:
		var mzr: float = m["z"] - pZ
		if mzr < 0 or mzr > C.DRAW_DISTANCE:
			continue
		Obs.draw_magnet(self, m, mzr, _vt, g.time)

	# --- PADDLE ENNEMI (cadre ROUGE adverse, à sa profondeur) ---
	if g.enemyActive:
		var ezr: float = g.enemyZ - pZ
		if ezr > 0.0 and ezr < C.DRAW_DISTANCE:
			var ec := _proj(g.enemy.x, g.enemy.y, ezr)
			var ehw: float = absf(_proj(g.enemy.x + g.enemy.eff_hw(), g.enemy.y, ezr)["sx"] - ec["sx"])
			var ehh: float = absf(_proj(g.enemy.x, g.enemy.y + g.enemy.eff_hh(), ezr)["sy"] - ec["sy"])
			var er := Rect2(ec["sx"] - ehw, ec["sy"] - ehh, ehw * 2.0, ehh * 2.0)
			draw_rect(er, Color(1.0, 0.2, 0.2, 0.18), true)
			draw_rect(er, Color(1.0, 0.35, 0.2, 0.85), false, 3.0)
			draw_rect(er, Color(1, 1, 1, 0.6), false, 1.0)

	# --- raquette (plan joueur, zr=0) : SQUASH&STRETCH à l'impact + forme MORPH + cadre néon ---
	var dh := g.time - _padHitT
	var sqx := 1.0; var sqy := 1.0
	if dh >= 0.0 and dh < 0.24:
		var osc := exp(-dh * 13.0) * sin(dh * 42.0)  # rebond amorti (s'aplatit puis ressort)
		sqx = 1.0 + 0.18 * osc
		sqy = 1.0 - 0.13 * osc
	var phw := g.paddle.eff_hw() * sqx
	var phh := g.paddle.eff_hh() * sqy
	var pc := _proj(g.paddle.x, g.paddle.y, 0.0)
	var pcen := Vector2(pc["sx"], pc["sy"])
	var psx: float = absf(_proj(g.paddle.x + phw, g.paddle.y, 0.0)["sx"] - pc["sx"])
	var psy: float = absf(_proj(g.paddle.x, g.paddle.y + phh, 0.0)["sy"] - pc["sy"])
	var shp := g.shape_morph()
	if shp >= 0:
		Obs.shape_path(self, pcen.x, pcen.y, psx, psy, shp, Color(acc.r, acc.g, acc.b, 0.18), true)
		Obs.shape_path(self, pcen.x, pcen.y, psx, psy, shp, Color(1, 1, 1, 0.95), false, 3.0)
	else:
		var prect := Rect2(pcen.x - psx, pcen.y - psy, psx * 2.0, psy * 2.0)
		draw_rect(prect, Color(acc.r, acc.g, acc.b, 0.16), true)        # voile translucide
		draw_rect(prect, Color(acc.r, acc.g, acc.b, 0.55), false, 6.0)  # glow épais (bloom)
		draw_rect(prect, Color(1, 1, 1, 0.95), false, 2.0)             # cœur blanc néon

	# --- balles ---
	for b in g.balls:
		var bzr: float = b.z - pZ
		if bzr < -10 or bzr > C.DRAW_DISTANCE:
			continue
		var bp := _proj(b.x, b.y, maxf(bzr, 0.0))
		var rad: float = maxf(5.0, C.BALL_R * bp["scale"] * 1.25)  # plus GROSSE (demande David)
		var bc := Vector2(bp["sx"], bp["sy"])
		# BILLE D'ACIER (demande David) : halo thème + sphère métal OMBRÉE (dégradé par cercles
		# décalés vers la source de lumière haut-gauche) + reflet néon du couloir + point spéculaire.
		# BILLE D'ACIER CHROME (demande David) : métal qui REFLÈTE le décor néon — le SOL (couleur
		# thème) se reflète dans l'hémisphère bas, le PLAFOND (accent) en haut, + point spéculaire.
		var lit := bc + Vector2(-rad * 0.30, -rad * 0.36)            # source lumière haut-gauche
		# (halo retiré — demande David : « pas de halo autour de la boule »)
		draw_circle(bc, rad, Color(0.07, 0.08, 0.11))                               # chrome sombre (base ronde)
		draw_circle(bc + Vector2(0, rad * 0.42), rad * 0.72, Color(col.r, col.g, col.b, 0.55))   # reflet du SOL néon (bas)
		draw_circle(bc + Vector2(0, -rad * 0.46), rad * 0.58, Color(acc.r, acc.g, acc.b, 0.40))  # reflet du PLAFOND (haut)
		draw_circle(lit, rad * 0.52, Color(0.72, 0.78, 0.88, 0.85))                 # métal éclairé
		draw_circle(lit, rad * 0.30, Color(0.90, 0.94, 1.0))                        # haute lumière
		draw_circle(lit, rad * 0.14, Color(1, 1, 1))                                # spéculaire (point chaud)
		draw_arc(bc, rad * 0.86, 0.2, 1.6, 18, Color(col.r, col.g, col.b, 0.7), maxf(1.0, rad * 0.11)) # arête reflet thème
		draw_circle(bc, rad, Color(0.80, 0.87, 1.0, 0.5), false, maxf(1.2, rad * 0.06))             # liseré chrome

	# --- BOOST : warp « hyperspace » radial depuis le point de fuite (demande David : meilleur effet) ---
	_draw_boost(_boostT)
	# --- FX par-dessus le monde (particules, popups PERFECT, vignette combo, speed-lines) ---
	fx.draw(self, g, _vt, _font)
	draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)  # HUD non secoué
	_draw_hud(g, col)

func _draw_gate(w: Dictionary, zr: float, col: Color) -> void:
	if w.get("kind") == "multi":
		_draw_multi_gate(w, zr, col)
		return
	var gap := Level.gate_gap(w, game.time)
	var fade := clampf(1.0 - zr / C.DRAW_DISTANCE, 0.0, 1.0)
	# Le mur s'étend jusqu'aux PAROIS du tunnel = frame visible (±rhw/±rhh), comme le web → collé pile.
	var W: float = _vt["rhw"]; var H: float = _vt["rhh"]
	var hl: float = gap["x"] - gap["hw"]; var hr: float = gap["x"] + gap["hw"]
	var ht: float = gap["y"] - gap["hh"]; var hb: float = gap["y"] + gap["hh"]
	# Ouverture touchant le bord du MONDE → étendue jusqu'au bord du CADRE (aucun liseré, dalle pleine).
	var snapped := false
	var EPS := 0.5
	if hl <= -C.HALF_W + EPS:
		hl = -W; snapped = true
	if hr >= C.HALF_W - EPS:
		hr = W; snapped = true
	if ht <= -C.HALF_H + EPS:
		ht = -H; snapped = true
	if hb >= C.HALF_H - EPS:
		hb = H; snapped = true
	var ftl := _proj(-W, -H, zr)
	var fbr := _proj(W, H, zr)
	var htl := _proj(hl, ht, zr)
	var hbr := _proj(hr, hb, zr)
	var fx0: float = ftl["sx"]; var fy0: float = ftl["sy"]; var fx1: float = fbr["sx"]; var fy1: float = fbr["sy"]
	var hx0: float = htl["sx"]; var hy0: float = htl["sy"]; var hx1: float = hbr["sx"]; var hy1: float = hbr["sy"]
	# MUR PLEIN OPAQUE couleur du thème (Amiga) — l'ouverture = TROU NOIR rectangulaire + liseré blanc.
	var k := 0.32 + 0.55 * fade
	var fr := col.r * k
	var fg := col.g * k
	var fb := col.b * k
	if w.get("flashAt") != null and game.time - w["flashAt"] < 0.16:
		var fl := maxf(0.0, 1.0 - (game.time - w["flashAt"]) / 0.16)
		fr = fr + (1.0 - fr) * fl; fg = fg + (1.0 - fg) * fl; fb = fb + (1.0 - fb) * fl
	var fill := Color(fr, fg, fb, fade)
	# TROU NOIR (l'ouverture à franchir) — fond du trou
	draw_rect(Rect2(hx0, hy0, hx1 - hx0, hy1 - hy0), Color(0, 0, 0, fade), true)
	# 4 dalles PLEINES autour de l'ouverture
	draw_rect(Rect2(fx0, fy0, fx1 - fx0, hy0 - fy0), fill, true)                 # haut
	draw_rect(Rect2(fx0, hy1, fx1 - fx0, fy1 - hy1), fill, true)                 # bas
	draw_rect(Rect2(fx0, hy0, hx0 - fx0, hy1 - hy0), fill, true)                 # gauche
	draw_rect(Rect2(hx1, hy0, fx1 - hx1, hy1 - hy0), fill, true)                 # droite
	# liseré BLANC de l'ouverture (jonction, comme l'original)
	draw_rect(Rect2(hx0, hy0, hx1 - hx0, hy1 - hy0), Color(1, 1, 1, 0.55 * fade), false, 1.5)
	# n° de stage peint sur le mur-bannière (façon Amiga)
	if _font != null and w.get("label") != null:
		var ls: float = _proj(0.0, 0.0, zr)["scale"]
		var fsz: int = int(clampf(60.0 * ls, 12.0, 48.0))
		var txt: String = w["label"]
		draw_string(_font, Vector2((fx0 + fx1) / 2.0 - txt.length() * fsz * 0.28, fy0 + fsz + 6.0), txt, HORIZONTAL_ALIGNMENT_LEFT, -1, fsz, Color(1, 1, 1, fade))

## MUR MULTI-CARTES : grille de plaques pleines (fermées) + trous noirs (cellules ouvertes au tick).
func _draw_multi_gate(w: Dictionary, zr: float, col: Color) -> void:
	var tick := Level.tick_of(game.time)
	var cols: int = int(w["gridCols"])
	var rows: int = int(w["gridRows"])
	var W: float = _vt["rhw"]
	var H: float = _vt["rhh"]
	var fade := clampf(1.0 - zr / C.DRAW_DISTANCE, 0.0, 1.0)
	var k := 0.32 + 0.55 * fade
	var plate := Color(col.r * k, col.g * k, col.b * k, fade)
	for cc in range(cols):
		for rr in range(rows):
			var x0 := -W + 2.0 * W * float(cc) / cols
			var x1 := -W + 2.0 * W * float(cc + 1) / cols
			var y0 := -H + 2.0 * H * float(rr) / rows
			var y1 := -H + 2.0 * H * float(rr + 1) / rows
			var p0 := _proj(x0, y0, zr)
			var p1 := _proj(x1, y1, zr)
			var rect := Rect2(p0["sx"], p0["sy"], p1["sx"] - p0["sx"], p1["sy"] - p0["sy"])
			if Level.gate_cell_open(w, cc, rr, tick):
				draw_rect(rect, Color(0, 0, 0, fade), true)                       # cellule OUVERTE = trou noir
			else:
				draw_rect(rect, plate, true)                                      # plaque FERMÉE (couleur thème)
				draw_rect(rect, Color(1, 1, 1, 0.5 * fade), false, 1.0)           # liseré blanc

func acc_of(col: Color) -> Color:
	return Color(minf(1.0, col.r + 0.3), minf(1.0, col.g + 0.3), minf(1.0, col.b + 0.3))

## Chiffres LED 7-segments (fidélité Amiga : score/timer rouge). m = masque a..g (bits 1..64).
const _SEG := [63, 6, 91, 79, 102, 109, 125, 7, 127, 111]  # 0..9
func _led_width(n: int, h: float) -> float:
	return float(n) * (h * 0.58 + h * 0.30)
func _draw_led(px: float, py: float, text: String, h: float, col: Color) -> void:
	var w := h * 0.58
	var th := maxf(1.5, h * 0.16)
	var gap := h * 0.30
	var cx := px
	var dim := Color(col.r, col.g, col.b, 0.10)  # segments éteints faiblement visibles (réalisme LED)
	for ch in text:
		if ch < "0" or ch > "9":
			cx += w + gap
			continue
		var m: int = _SEG[ch.to_int()]
		var x0 := cx
		var y0 := py
		var ym := py + h * 0.5
		var y1 := py + h
		var segs := [
			[Vector2(x0, y0), Vector2(x0 + w, y0)], [Vector2(x0 + w, y0), Vector2(x0 + w, ym)],
			[Vector2(x0 + w, ym), Vector2(x0 + w, y1)], [Vector2(x0, y1), Vector2(x0 + w, y1)],
			[Vector2(x0, ym), Vector2(x0, y1)], [Vector2(x0, y0), Vector2(x0, ym)],
			[Vector2(x0, ym), Vector2(x0 + w, ym)],
		]
		for i in range(7):
			var on := (m & (1 << i)) != 0
			draw_line(segs[i][0], segs[i][1], col if on else dim, th)
		cx += w + gap

## Petite sphère métal (vie HUD).
func _draw_life_orb(c: Vector2, r: float, col: Color) -> void:
	var lit := c + Vector2(-r * 0.3, -r * 0.34)
	draw_circle(c, r, Color(0.08, 0.09, 0.12))
	draw_circle(c + Vector2(0, r * 0.4), r * 0.7, Color(col.r, col.g, col.b, 0.5))
	draw_circle(lit, r * 0.5, Color(0.75, 0.8, 0.9, 0.85))
	draw_circle(lit, r * 0.22, Color(1, 1, 1))

func _draw_hud(g: Game, col: Color) -> void:
	if _font == null:
		return
	var sz := get_viewport_rect().size
	var fs := 22
	var white := Color(1, 1, 1)
	# brouillard (malus fog) : vignette sombre
	if g.fogT > 0:
		var fog := clampf(g.fogT / 5.0, 0.0, 1.0) * 0.55
		draw_rect(Rect2(Vector2.ZERO, sz), Color(0, 0, 0, fog), true)
	draw_string(_font, Vector2(14, 30), "STAGE %d" % g.stage(), HORIZONTAL_ALIGNMENT_LEFT, -1, fs, col)
	# SCORE en LED rouge 7-segments, aligné à droite (fidélité Amiga).
	var sc := str(g.score)
	var ledH := 22.0
	_draw_led(sz.x - 14.0 - _led_width(sc.length(), ledH), 12.0, sc, ledH, Color(1.0, 0.16, 0.10))
	# TIME (temps de stage) en LED ambre, sous le score.
	var tm := "%03d" % int(maxf(0.0, g.stageTime))
	var ledT := 15.0
	_draw_led(sz.x - 14.0 - _led_width(tm.length(), ledT), 40.0, tm, ledT, Color(1.0, 0.55, 0.12))
	# vies = pile de SPHÈRES MÉTAL (à gauche, sous STAGE)
	var nlives: int = mini(g.lives, 12)
	for i in range(nlives):
		_draw_life_orb(Vector2(20.0 + i * 18.0, 58.0), 7.0, col)
	# chips d'effets actifs (loot)
	var chips: Array = []
	if g.pierceT > 0: chips.append(["PERCE", Color(1, 0.6, 1)])
	if g.shieldOn: chips.append(["BOUCLIER", Color(0.7, 0.9, 1)])
	if g.scoreMulT > 0: chips.append(["×2", Color(1, 0.9, 0.3)])
	if g.twinActive: chips.append(["2e RAQ", Color(0.4, 0.9, 1)])
	if g.glue: chips.append(["COLLE", Color(0.9, 0.8, 0.3)])
	if g.fastT > 0: chips.append(["RAPIDE", Color(1, 0.4, 0.3)])
	var cx := 14.0
	for c in chips:
		var label: String = c[0]
		var w := label.length() * 9.0 + 12.0
		draw_rect(Rect2(cx, sz.y - 34, w, 20), Color(c[1].r, c[1].g, c[1].b, 0.25), true)
		draw_string(_font, Vector2(cx + 6, sz.y - 19), label, HORIZONTAL_ALIGNMENT_LEFT, -1, 13, c[1])
		cx += w + 6.0
	var st := g.status
	if st == "ready":
		_center(g, "ESPACE / clic = LANCER", sz, 0)
	elif st == "paused":
		_center(g, "PAUSE (P)", sz, 0)
	elif st == "gameover":
		_center(g, "GAME OVER", sz, -16)
		_center(g, "R = rejouer", sz, 16)
	elif st == "win":
		_center(g, "ULTIMATE LIGHT", sz, -16)
		_center(g, "VICTOIRE — R = rejouer", sz, 16)
	elif st == "title":
		_center(g, "RICOCHEY", sz, -16)
		_center(g, "espace / tap = jouer", sz, 16)
		_center(g, ("MODE : ENDLESS" if g.endless else "MODE : CAMPAGNE 50") + "   (E)", sz, 48)
	if demo:
		draw_string(_font, Vector2(sz.x / 2 - 30, sz.y - 16), "DÉMO", HORIZONTAL_ALIGNMENT_LEFT, -1, 16, Color(1, 1, 0.3))

func _center(g: Game, text: String, sz: Vector2, dy: float) -> void:
	draw_string(_font, Vector2(sz.x / 2 - text.length() * 6.0, sz.y / 2 + dy), text, HORIZONTAL_ALIGNMENT_LEFT, -1, 24, Color(1, 1, 1))

## BOOST : traits de vitesse radiaux qui FUIENT vers l'extérieur depuis le point de fuite (effet
## hyperspace). Intensité = `amt` (rampe sur game.boostFx). Le bloom les fait briller.
func _draw_boost(amt: float) -> void:
	if amt < 0.03:
		return
	var sz := get_viewport_rect().size
	var ctr := Vector2(_vt["cx"], _vt["cy"])
	var diag := sz.length() * 0.55
	var t := game.time
	var n := 30
	for i in range(n):
		var ang := TAU * (float(i) + 0.5) / n + sin(float(i) * 2.3) * 0.15
		var dir := Vector2(cos(ang), sin(ang))
		var ph := fmod(float(i) * 0.6180339 + t * (1.2 + 1.8 * amt), 1.0)  # fuite vers l'extérieur
		var r0 := (0.14 + ph * 0.86) * diag
		var seg := (28.0 + 150.0 * amt) * (0.5 + ph)
		var p0 := ctr + dir * r0
		var p1 := ctr + dir * (r0 + seg)
		var a := (0.10 + 0.55 * amt) * (0.35 + 0.65 * ph)
		draw_line(p0, p1, Color(0.75, 0.95, 1.0, a), 1.0 + 2.5 * amt)
	draw_circle(ctr, diag * 0.05 * amt, Color(0.8, 0.95, 1.0, 0.12 * amt))  # cœur de vitesse
