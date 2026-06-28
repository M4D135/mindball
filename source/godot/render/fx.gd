## fx.gd — Système d'effets visuels (juice) porté de web/src/render/fx.ts + les parties FX de
## web/src/render/renderer.ts (updateSpeedFeel / drawSpeedLines / drawComboGlow / hit-stop).
## Instance RefCounted autonome : possède son état mutable, ne dépend que de (game, ViewTransform)
## passés à chaque appel. Pensé pour main.gd : `var fx := Fx.new()` puis ingest()/update()/draw().
##
## API publique :
##   ingest(game, vt)            — lit game.events + game.balls : spawn particules/floats/rings/trails,
##                                  enregistre l'emphase (shake/flash hit-stop, énergie de combo, vitesse).
##   update(dt)                  — avance particules/floats/rings, décroît shake/flash/énergie.
##   draw(ci, game, vt, font)    — dessine traînées, particules, rings, floats PERFECT, lignes de vitesse,
##                                  vignette de combo, flash de hit-stop. (font optionnelle pour le texte.)
##   shake_offset()              — décalage écran courant du screen-shake (main.gd l'applique).
##
## NOTE : on dessine BRILLANT (alpha additif simulé) — un bloom global fera « glow » par-dessus.
## Pas de blend "lighter" par appel (le _draw d'un Node2D n'en a pas) : alpha vif + bloom suffisent.
extends RefCounted

const C := preload("res://core/constants.gd")
const Persp := preload("res://render/projection.gd")

const MAX_PARTICLES := 400          # plafond dur (borne le pire cas multiball)
const MAX_FLOATS := 24

# --- pools (Array de Dictionary) ---
var _particles: Array = []          # {sx,sy,vx,vy,age,life,size,c:Color}
var _rings: Array = []              # {sx,sy,age,life,r,c:Color,fill:bool}
var _floats: Array = []             # {text,sx,sy,age,life,c:Color,size,big:bool}

# --- emphase écran (game-feel) ---
var shake := 0.0
var flash_t := 0.0
var _prev_hit_stop := 0.0
var _combo_prev := 0
var _combo_pop_t := 0.0
var _combo_energy := 0.0
var _combo_target := 0.0
# --- sensation de vitesse ---
var _speed_frac := 0.0
var _speed_target := 0.0
var _return_zip := 0.0
var _ret := 0.0
var _fov_punch := 0.0
var _zip_active := false
# --- temps interne (anim sin) ---
var _t_ms := 0.0
var _rng := RandomNumberGenerator.new()

func _init() -> void:
	_rng.seed = 0x12345678            # déterministe (pas de Math.random)


# ============================================================ INGEST
## Lit l'état du jeu de CETTE frame : spawn les effets liés aux événements + enregistre l'emphase.
## game.events = Array de Dictionary {type,depth,speed,x,y,points,mat}. Doit être appelé AVANT le
## prochain game.step() (qui vide events).
func ingest(game, vt: Dictionary) -> void:
	if vt.is_empty():
		return
	var acc: Vector3i = C.ACCENTS[game.theme_index() % C.ACCENTS.size()]

	# --- emphase shake/flash par événement (port renderer.ts ~175-184) ---
	for ev in game.events:
		var typ: String = ev["type"]
		if typ == "break":
			shake = maxf(shake, 6.0); flash_t = maxf(flash_t, 0.13)
		elif typ == "lose":
			shake = maxf(shake, 9.0); flash_t = maxf(flash_t, 0.2)
		elif typ == "paddle":
			flash_t = maxf(flash_t, 0.04)
		elif typ == "gate" or typ == "obstacle":
			shake = maxf(shake, 3.0); flash_t = maxf(flash_t, 0.06)
		elif typ == "perfect":
			shake = maxf(shake, 6.0); flash_t = maxf(flash_t, 0.1)

	# --- HIT-STOP : sur le FRONT montant (hitStopT 0 -> >0), claque flash + secousse ---
	if game.hitStopT > 0.0 and _prev_hit_stop <= 0.0:
		flash_t = maxf(flash_t, 0.16)
		shake = maxf(shake, 7.0)
	_prev_hit_stop = game.hitStopT

	# --- COMBO : POP à chaque incrément, micro-secousse au break d'un gros combo, énergie lissée ---
	if game.combo > _combo_prev and game.combo >= 2:
		_combo_pop_t = 1.0
	if _combo_prev >= 5 and game.combo == 0:
		shake = maxf(shake, 2.5)
	_combo_prev = game.combo
	_combo_target = clampf((float(game.combo) - 2.0) / 12.0, 0.0, 1.0)

	# --- SENSATION DE VITESSE (balle libre la plus proche) + retour de proximité rapide ---
	_update_speed_feel(game)

	# --- spawns (lus depuis events / balls) ---
	_spawn_particles(game, vt)
	# _spawn_trails(game, vt, acc)  # TRAÎNÉE de balle RETIRÉE (demande David : « c nase »)
	_spawn_rings(game, vt)
	_spawn_floats(game, vt)


## Mesure la vélocité z RÉELLE de la balle la plus proche (vs MAX_VZ) → pilote l'intensité des
## lignes de vitesse. Détecte un RETOUR de proximité rapide (vz<0, proche, vite) → shake + FOV-punch.
func _update_speed_feel(game) -> void:
	var nd := INF
	var nvz := 0.0
	var has := false
	for b in game.balls:
		if b.stuck:
			continue
		var d: float = b.z - game.playerZ
		if d < 0.0:
			continue
		if d < nd:
			nd = d; nvz = b.vz; has = true
	_speed_target = minf(1.0, absf(nvz) / C.MAX_VZ) if has else 0.0
	var ret := 0.0
	if has and nvz < 0.0 and nd < C.PROX_REACT:
		ret = minf(1.0, (absf(nvz) / C.MAX_VZ) * (1.0 - nd / C.PROX_REACT) * 1.5)
	_ret = ret
	if ret > 0.5 and not _zip_active:
		_zip_active = true
		if game.status == "playing":
			shake = maxf(shake, 4.5 * ret)
		_fov_punch = maxf(_fov_punch, ret)
	elif ret < 0.25:
		_zip_active = false


# ============================================================ SPAWN
func _spawn_particles(game, vt: Dictionary) -> void:
	for ev in game.events:
		var typ: String = ev["type"]
		var n := 0
		var c := Color(1, 1, 1)
		var spd := 120.0
		var life := 0.5
		var size := 3.0
		if typ == "break":
			n = 22; c = Color(1.0, 0.667, 0.275); spd = 340.0; life = 0.68; size = 4.4
		elif typ == "powerup":
			n = 10; c = Color(1.0, 0.941, 0.588); spd = 160.0; life = 0.6; size = 3.0
		elif typ == "lose":
			n = 16; c = Color(1.0, 0.353, 0.353); spd = 270.0; life = 0.7; size = 3.5
		elif typ == "perfect":
			n = 20; c = Color(1.0, 0.882, 0.471); spd = 360.0; life = 0.72; size = 4.5
		elif typ == "gate" or typ == "obstacle":
			n = 7; c = Color(0.745, 0.882, 1.0); spd = 230.0; life = 0.34; size = 3.0
		elif typ == "wallX" or typ == "wallY":
			n = 4; c = Color(0.824, 0.902, 1.0); spd = 190.0; life = 0.3; size = 2.4
		else:
			continue
		var depth: float = maxf(0.0, float(ev["depth"]))
		var p := Persp.project(float(ev["x"]), float(ev["y"]), depth, vt)
		var sx: float = p["sx"]; var sy: float = p["sy"]; var sc: float = p["scale"]
		for i in n:
			var ang := _rng.randf() * TAU
			var v := spd * (0.4 + _rng.randf() * 0.6) * sc
			_push_particle(sx, sy, cos(ang) * v, sin(ang) * v, life, size * (0.6 + sc), c)
		# BRIQUE CASSÉE : éclats blancs ULTRA-vifs et brefs par-dessus le nuage orange.
		if typ == "break":
			for i in 10:
				var a := _rng.randf() * TAU
				var v := 470.0 * (0.5 + _rng.randf() * 0.7) * sc
				_push_particle(sx, sy, cos(a) * v, sin(a) * v, 0.3, 2.8 * (0.6 + sc), Color(1, 1, 1))
		# PERFECT : étoile à 5 pointes dorées + cœur d'étincelles blanches (star/spark burst).
		if typ == "perfect":
			for s in 5:
				var a := -PI / 2.0 + float(s) * (TAU / 5.0)
				var v := 520.0 * sc
				_push_particle(sx, sy, cos(a) * v, sin(a) * v, 0.6, 5.0 * (0.6 + sc), Color(1.0, 0.941, 0.706))
			for i in 10:
				var a := _rng.randf() * TAU
				var v := 300.0 * (0.4 + _rng.randf() * 0.8) * sc
				_push_particle(sx, sy, cos(a) * v, sin(a) * v, 0.4, 2.6 * (0.6 + sc), Color(1, 1, 1))


## TRAÎNÉE de balle : streak additif coloré par l'accent du thème, plus LONG/GROS/CLAIR à grande
## vitesse (|vz| vs MAX_VZ), blanchi en accélérant. acc = accent du thème (Vector3i 0..255).
func _spawn_trails(game, vt: Dictionary, acc: Vector3i) -> void:
	for b in game.balls:
		if b.stuck:
			continue
		var zr: float = b.z - game.playerZ
		if zr < 0.0 or zr > C.DRAW_DISTANCE:
			continue
		var frac := minf(1.0, absf(b.vz) / C.MAX_VZ)
		var p := Persp.project(b.x, b.y, zr, vt)
		var sc: float = p["scale"]
		var cr := minf(255.0, acc.x * 0.6 + 90.0 + 90.0 * frac)
		var cg := minf(255.0, acc.y * 0.6 + 100.0 + 80.0 * frac)
		var cb := minf(255.0, acc.z * 0.6 + 110.0 + 60.0 * frac)
		var col := Color(cr / 255.0, cg / 255.0, cb / 255.0)
		var life := 0.22 + 0.42 * frac
		var sz := maxf(2.0, C.BALL_R * sc * (0.55 + 0.25 * frac))
		var n := 2 if frac > 0.5 else 1
		for i in n:
			var jx := (_rng.randf() * 2.0 - 1.0) * C.BALL_R * 0.18 * sc
			var jy := (_rng.randf() * 2.0 - 1.0) * C.BALL_R * 0.18 * sc
			_push_particle(p["sx"] + jx, p["sy"] + jy, 0.0, 0.0, life, sz, col, float(i) * life * 0.18)


func _spawn_rings(game, vt: Dictionary) -> void:
	for ev in game.events:
		var typ: String = ev["type"]
		var col = _ring_color(typ)
		if col == null:
			continue
		var depth: float = maxf(0.0, float(ev["depth"]))
		var p := Persp.project(float(ev["x"]), float(ev["y"]), depth, vt)
		var sx: float = p["sx"]; var sy: float = p["sy"]; var sc: float = p["scale"]
		_rings.append({"sx": sx, "sy": sy, "age": 0.0, "life": 0.4, "r": 12.0 + 26.0 * sc, "c": col, "fill": false})
		# Impact mur/obstacle : FLASH BLANC vif et bref au point d'impact.
		if typ == "wallX" or typ == "wallY" or typ == "gate" or typ == "obstacle":
			_rings.append({"sx": sx, "sy": sy, "age": 0.0, "life": 0.16, "r": 8.0 + 20.0 * sc, "c": Color(1, 1, 1), "fill": true})
		# PERFECT : grand anneau doré qui s'ouvre + cœur blanc bref.
		if typ == "perfect":
			_rings.append({"sx": sx, "sy": sy, "age": 0.0, "life": 0.55, "r": 30.0 + 60.0 * sc, "c": Color(1.0, 0.922, 0.588), "fill": false})
			_rings.append({"sx": sx, "sy": sy, "age": 0.0, "life": 0.2, "r": 10.0 + 24.0 * sc, "c": Color(1, 1, 1), "fill": true})


func _ring_color(typ: String):
	match typ:
		"wallX", "wallY", "gate", "obstacle", "electric":
			return Color(1, 1, 1)
		"far":
			return Color(150.0 / 255.0, 170.0 / 255.0, 1.0)
		"break":
			return Color(1.0, 180.0 / 255.0, 80.0 / 255.0)
		"paddle":
			return Color(120.0 / 255.0, 230.0 / 255.0, 1.0)
		"perfect":
			return Color(1.0, 225.0 / 255.0, 130.0 / 255.0)
	return null


func _spawn_floats(game, vt: Dictionary) -> void:
	for ev in game.events:
		var typ: String = ev["type"]
		var pts := int(ev.get("points", 0))
		# PERFECT : gros popup « PERFECT! » qui POP (scale-in) + bonus dessous.
		if typ == "perfect":
			var pp := Persp.project(float(ev["x"]), float(ev["y"]), maxf(0.0, float(ev["depth"])), vt)
			_floats.append({"text": "PERFECT!", "sx": pp["sx"], "sy": pp["sy"] - 18.0, "age": 0.0, "life": 1.15, "c": Color(1.0, 0.902, 0.549), "size": 30.0, "big": true})
			if pts > 0:
				_floats.append({"text": "+" + str(pts), "sx": pp["sx"], "sy": pp["sy"] + 10.0, "age": 0.0, "life": 0.95, "c": Color(1.0, 0.961, 0.745), "size": 18.0, "big": false})
			continue
		var text := ""
		var col := Color(1, 1, 1)
		var size := 18.0
		if typ == "paddle":
			text = "+" + str(pts); col = Color(120.0 / 255.0, 1.0, 200.0 / 255.0); size = 22.0 if pts >= 250 else 18.0
		elif typ == "break":
			text = "+" + str(pts); col = Color(1.0, 190.0 / 255.0, 90.0 / 255.0)
		elif typ == "powerup":
			text = "+" + str(pts); col = Color(1.0, 240.0 / 255.0, 120.0 / 255.0); size = 20.0
		else:
			continue
		var p := Persp.project(float(ev["x"]), float(ev["y"]), maxf(0.0, float(ev["depth"])), vt)
		_floats.append({"text": text, "sx": p["sx"], "sy": p["sy"] - 14.0, "age": 0.0, "life": 0.85, "c": col, "size": size, "big": false})
	if _floats.size() > MAX_FLOATS:
		_floats = _floats.slice(_floats.size() - MAX_FLOATS)


func _push_particle(sx: float, sy: float, vx: float, vy: float, life: float, size: float, c: Color, age := 0.0) -> void:
	_particles.append({"sx": sx, "sy": sy, "vx": vx, "vy": vy, "age": age, "life": life, "size": size, "c": c})


# ============================================================ UPDATE
func update(dt: float) -> void:
	if dt <= 0.0:
		return
	if dt > 0.1:
		dt = 0.1
	_t_ms += dt * 1000.0

	# particules : avance + purge des mortes + plafond dur.
	var alive: Array = []
	for p in _particles:
		p["age"] += dt
		p["sx"] += p["vx"] * dt
		p["sy"] += p["vy"] * dt
		if p["age"] < p["life"]:
			alive.append(p)
	if alive.size() > MAX_PARTICLES:
		alive = alive.slice(alive.size() - MAX_PARTICLES)  # jette les plus vieilles
	_particles = alive

	# rings : avance + purge.
	var rkeep: Array = []
	for r in _rings:
		r["age"] += dt
		if r["age"] < r["life"]:
			rkeep.append(r)
	_rings = rkeep

	# floats : avance (montée) + purge.
	var fkeep: Array = []
	for f in _floats:
		f["age"] += dt
		f["sy"] -= dt * (30.0 if f["big"] else 42.0)
		if f["age"] < f["life"]:
			fkeep.append(f)
	_floats = fkeep

	# emphase / sensations : décroissances lissées.
	shake = maxf(0.0, shake - dt * 28.0)
	flash_t = maxf(0.0, flash_t - dt)
	_speed_frac += (_speed_target - _speed_frac) * minf(1.0, dt * 14.0)
	_combo_energy += (_combo_target - _combo_energy) * minf(1.0, dt * 6.0)
	_combo_pop_t = maxf(0.0, _combo_pop_t - dt * 3.2)
	_fov_punch = maxf(0.0, _fov_punch - dt * 4.5)
	_return_zip = maxf(_return_zip - dt * 4.0, _ret)


# ============================================================ DRAW
## Dessine tout l'overlay FX sur le CanvasItem `ci` (le Node2D du renderer). font optionnelle :
## sans police, le texte des floats est ignoré (le reste se dessine quand même).
func draw(ci: CanvasItem, game, vt: Dictionary, font: Font = null) -> void:
	if vt.is_empty():
		return
	var sz: Vector2 = ci.get_viewport_rect().size
	_draw_speed_lines(ci, vt, sz)
	_draw_rings(ci)
	_draw_particles(ci)
	_draw_floats(ci, font)
	_draw_combo_glow(ci, sz)
	# Flash plein écran à l'impact (par-dessus tout).
	if flash_t > 0.0:
		ci.draw_rect(Rect2(Vector2.ZERO, sz), Color(1, 1, 1, minf(0.32, flash_t * 2.5)), true)


## Particules rondes vives (glow par bloom) — traînée + éclats. Alpha décroît avec l'âge.
func _draw_particles(ci: CanvasItem) -> void:
	for p in _particles:
		var t: float = 1.0 - p["age"] / p["life"]
		var r: float = p["size"] * (0.5 + 0.8 * t)
		var c: Color = p["c"]
		ci.draw_circle(Vector2(p["sx"], p["sy"]), r, Color(c.r, c.g, c.b, t * 0.7))


func _draw_rings(ci: CanvasItem) -> void:
	for r in _rings:
		var t: float = r["age"] / r["life"]
		var c: Color = r["c"]
		var center := Vector2(r["sx"], r["sy"])
		if r["fill"]:
			# FLASH BLANC plein qui s'efface vite (point d'impact balle↔mur).
			ci.draw_circle(center, r["r"] * (1.0 - 0.5 * t), Color(c.r, c.g, c.b, 1.0 - t), true)
		else:
			ci.draw_circle(center, r["r"] * (0.4 + t), Color(c.r, c.g, c.b, 1.0 - t), false, 2.0)


func _draw_floats(ci: CanvasItem, font: Font) -> void:
	if font == null:
		return
	for f in _floats:
		var age: float = f["age"]; var life: float = f["life"]
		var a := clampf(((life - age) / life) * 1.4, 0.0, 1.0)
		var fs: float = f["size"]
		if f["big"]:
			# POP : scale-in vif (overshoot léger) puis tenue → claque comme un popup Nintendo.
			var tt := minf(1.0, age / 0.16)
			fs = f["size"] * (0.4 + 0.75 * tt + 0.18 * sin(tt * PI))
		var text: String = f["text"]
		var fsz := maxi(8, int(fs))
		var c: Color = f["c"]
		# centrage approximatif (draw_string aligne à gauche) — largeur ≈ longueur×taille×0.5.
		var px: float = f["sx"] - text.length() * fs * 0.28
		ci.draw_string(font, Vector2(px, f["sy"]), text, HORIZONTAL_ALIGNMENT_LEFT, -1, fsz, Color(c.r, c.g, c.b, a))


## Lignes de vitesse radiales fuyant le point de fuite (sensation de vitesse hors boost) + whoosh
## chromatique magenta/cyan sur un RETOUR de proximité rapide. Intensité = vitesse z réelle / zip.
func _draw_speed_lines(ci: CanvasItem, vt: Dictionary, sz: Vector2) -> void:
	var speed_it := maxf(0.0, (_speed_frac - 0.30) / 0.70)
	var zip := _return_zip
	if speed_it < 0.05 and zip < 0.05:
		return
	var cx: float = vt["cx"]; var cy: float = vt["cy"]
	var center := Vector2(cx, cy)
	var R := sqrt(sz.x * sz.x + sz.y * sz.y) * 0.5
	# lignes radiales : plus nombreuses/longues/vives avec la vitesse.
	if speed_it >= 0.05:
		var n := int(round(12.0 + 10.0 * speed_it))
		var col := Color(180.0 / 255.0, 210.0 / 255.0, 1.0, 0.18 * speed_it)
		for i in n:
			var a := (float(i) / float(n)) * TAU + _t_ms * 0.0003
			var dir := Vector2(cos(a), sin(a))
			ci.draw_line(center + dir * (R * 0.34), center + dir * (R * (0.5 + 0.45 * speed_it)), col, 1.5)
	# WHOOSH CHROMATIQUE : dédoublé magenta/cyan = « zip » net qui claque sur un retour rapide.
	if zip > 0.05:
		var m := int(round(10.0 + 16.0 * zip))
		var off := 3.0 + 6.0 * zip
		var w := 1.5 + 1.5 * zip
		var mag := Color(1.0, 70.0 / 255.0, 200.0 / 255.0, 0.30 * zip)
		var cya := Color(70.0 / 255.0, 220.0 / 255.0, 1.0, 0.30 * zip)
		for i in m:
			var a := (float(i) / float(m)) * TAU + _t_ms * 0.0016
			var ca := cos(a); var sa := sin(a)
			var r0 := R * 0.16; var r1 := R * (0.55 + 0.5 * zip)
			ci.draw_line(Vector2(cx + ca * r0 - off, cy + sa * r0), Vector2(cx + ca * r1 - off, cy + sa * r1), mag, w)
			ci.draw_line(Vector2(cx + ca * r0 + off, cy + sa * r0), Vector2(cx + ca * r1 + off, cy + sa * r1), cya, w)


## COMBO ENERGY : edge-glow pulsant dont la teinte CHAUFFE avec le combo (cyan → or → rose) et
## l'intensité suit comboEnergy. Approximé par des cadres concentriques (pas de gradient radial natif).
func _draw_combo_glow(ci: CanvasItem, sz: Vector2) -> void:
	if _combo_energy <= 0.02:
		return
	var e := _combo_energy
	var pulse := 0.7 + 0.3 * sin(_t_ms * 0.012)
	var cr: float; var cg: float; var cb: float
	if e < 0.5:
		var t := e / 0.5; cr = 80.0 + 175.0 * t; cg = 220.0 - 20.0 * t; cb = 255.0 - 55.0 * t   # cyan → or
	else:
		var t := (e - 0.5) / 0.5; cr = 255.0; cg = 200.0 - 120.0 * t; cb = 70.0 + 150.0 * t       # or → rose
	var base_a := 0.16 * e * pulse
	var band := minf(sz.x, sz.y) * 0.05
	var bands := 5
	for i in bands:
		var inset := float(i) * band
		var w := sz.x - 2.0 * inset
		var h := sz.y - 2.0 * inset
		if w <= 0.0 or h <= 0.0:
			break
		var a := base_a * (1.0 - float(i) / float(bands))
		ci.draw_rect(Rect2(inset, inset, w, h), Color(cr / 255.0, cg / 255.0, cb / 255.0, a), false, band)


# ============================================================ SHAKE
## Décalage écran courant du screen-shake (main.gd l'applique via draw_set_transform).
func shake_offset() -> Vector2:
	if shake <= 0.2:
		return Vector2.ZERO
	return Vector2((_rng.randf() * 2.0 - 1.0) * shake, (_rng.randf() * 2.0 - 1.0) * shake)
