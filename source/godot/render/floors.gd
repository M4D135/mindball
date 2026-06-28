## floors.gd — SKINS de SOL thémés (port de renderer.ts : drawThemeSkin / drawDiscoFloor /
## tiledSkin / drawIceFloor / drawVoidField / drawInfernoFloor / drawCasinoFloor / drawStormFloor).
##
## Fichier AUTONOME : réimplémente en interne les helpers du web (corner/fade/fogA) pour ne
## dépendre que de la projection + des constantes. Appelé par main.gd :
##     const Floors := preload("res://render/floors.gd")
##     Floors.draw(self, game, _vt)   # self = ce Node2D (CanvasItem), dans _draw()
##
## RENDU : pas de blending additif par-appel en Godot. On émule le « lighter » du web en
## peignant des couleurs VIVES à alpha modéré — la passe de bloom globale fera briller.
## Tout est projeté à l'écran via corner()/project() EXACTEMENT comme tiledSkin (scroll = playerZ).
extends RefCounted

const C := preload("res://core/constants.gd")
const Persp := preload("res://render/projection.gd")

const RING_SPACING := 220.0

# ---------------------------------------------------------------- HELPERS (port web, internes)

## fade(zr) du web : atténuation quadratique avec la profondeur (1 près, 0 au loin).
static func _fade(zr: float) -> float:
	var t := clampf(1.0 - zr / C.DRAW_DISTANCE, 0.0, 1.0)
	return t * t

## fogA(zr) du web : fondu brouillard (1 près → 0 au loin) ; sert de coupure de perf.
static func _fogA(zr: float) -> float:
	return clampf((C.DRAW_DISTANCE - zr) / (C.DRAW_DISTANCE * 0.42), 0.0, 1.0)

## corner(sx,sy,zr) du web : projette un coin de la FRAME VISIBLE (±rhw/±rhh) → Vector2 écran.
static func _corner(sx: float, sy: float, zr: float, vt: Dictionary) -> Vector2:
	var p := Persp.project(sx * vt["rhw"], sy * vt["rhh"], zr, vt)
	return Vector2(p["sx"], p["sy"])

## Hash déterministe [0,1) — remplace Math.random (champ d'étoiles stable, pas de RNG).
static func _hash(n: float) -> float:
	var s := sin(n * 12.9898) * 43758.5453
	return s - floor(s)

## Taille écran reconstruite depuis le viewport (w = 2·cx exact ; h depuis cy/hudTop/hudBot).
static func _screen_size(vt: Dictionary) -> Vector2:
	var w: float = 2.0 * vt["cx"]
	var h: float = 2.0 * vt["cy"] - float(vt.get("hudTop", 0.0)) + float(vt.get("hudBot", 0.0))
	return Vector2(w, h)

# ---------------------------------------------------------------- BASE DAMIER (tiledSkin)

## Peint UNE paroi de carreaux (port verbatim de la closure `tile` de tiledSkin/drawDiscoFloor).
## color_at(c, row, t, fz, ff) -> Color : le web ne passe que vis=fz*ff, mais on expose fz ET ff
## séparément car le disco a besoin des deux ((0.10 + 0.28·fz)·ff). Pour les autres skins, vis = fz·ff.
static func _tile_wall(ci: CanvasItem, vt: Dictionary, scroll: float, t: float, color_at: Callable, cols: int, step: float, fixed_y: bool, edge: float, checker: bool) -> void:
	var far := C.DRAW_DISTANCE
	var z := step - fmod(scroll, step)
	while z < far:
		if z < 1.0:
			z += step
			continue
		var ff := _fogA(z)
		if ff < 0.05:
			return  # carreaux lointains invisibles → on arrête (perf), comme le `break` du web
		var z2 := z + step
		var fz := _fade(z)
		var row := int(round((z + scroll) / step))
		for c in cols:
			if checker and ((c + row) & 1) == 0:
				continue  # 1 carreau sur 2 (damier)
			var u0 := -1.0 + (2.0 * c) / cols
			var u1 := -1.0 + (2.0 * (c + 1)) / cols
			var a: Vector2
			var b: Vector2
			var cc: Vector2
			var d: Vector2
			if fixed_y:
				a = _corner(u0, edge, z, vt); b = _corner(u1, edge, z, vt)
				cc = _corner(u1, edge, z2, vt); d = _corner(u0, edge, z2, vt)
			else:
				a = _corner(edge, u0, z, vt); b = _corner(edge, u1, z, vt)
				cc = _corner(edge, u1, z2, vt); d = _corner(edge, u0, z2, vt)
			var col: Color = color_at.call(c, row, t, fz, ff)
			if col.a <= 0.001:
				continue
			ci.draw_colored_polygon(PackedVector2Array([a, b, cc, d]), col)
		z += step

## tiledSkin : 4 parois (sol + plafond toujours ; gauche + droite si side_walls).
static func _tiled_skin(ci: CanvasItem, vt: Dictionary, scroll: float, t: float, color_at: Callable, cols := 6, step_mul := 1.4, checker := true, side_walls := true) -> void:
	var step := RING_SPACING * step_mul
	_tile_wall(ci, vt, scroll, t, color_at, cols, step, true, 1.0, checker)   # SOL
	_tile_wall(ci, vt, scroll, t, color_at, cols, step, true, -1.0, checker)  # PLAFOND
	if side_walls:
		_tile_wall(ci, vt, scroll, t, color_at, cols, step, false, -1.0, checker)  # GAUCHE
		_tile_wall(ci, vt, scroll, t, color_at, cols, step, false, 1.0, checker)    # DROITE

# ---------------------------------------------------------------- SKINS

## DISCO : damier dancefloor néon dont la couleur défile dans le temps (port de drawDiscoFloor).
static func _draw_disco(ci: CanvasItem, vt: Dictionary, scroll: float, t: float) -> void:
	var pal := [
		Color8(255, 40, 140), Color8(40, 200, 255), Color8(255, 210, 40),
		Color8(120, 255, 90), Color8(180, 80, 255), Color8(255, 120, 40),
	]
	var tstep := int(t * 4.0)
	var n := pal.size()
	var color_at := func(c: int, row: int, _t: float, fz: float, ff: float) -> Color:
		var col: Color = pal[posmod(c + row * 3 + tstep, n)]
		col.a = (0.10 + 0.28 * fz) * ff
		return col
	_tiled_skin(ci, vt, scroll, t, color_at, 6, 1.4, true, true)

## ICE : grille frostée bleu-blanc, scintillement cristallin (port de drawIceFloor).
static func _draw_ice(ci: CanvasItem, vt: Dictionary, scroll: float, t: float) -> void:
	var color_at := func(c: int, row: int, tt: float, fz: float, ff: float) -> Color:
		var vis := fz * ff
		var sh := 0.5 + 0.5 * sin(tt * 2.2 + row * 0.7 + c * 1.1)
		var a := (0.05 + 0.16 * vis) * (0.55 + 0.45 * sh)
		return Color((170.0 + 50.0 * sh) / 255.0, (225.0 + 25.0 * sh) / 255.0, 1.0, a)
	_tiled_skin(ci, vt, scroll, t, color_at, 6, 1.4, true, true)

## CASINO : damier néon clinquant qui clignote vite (port de drawCasinoFloor).
static func _draw_casino(ci: CanvasItem, vt: Dictionary, scroll: float, t: float) -> void:
	var pal := [
		Color8(255, 60, 70), Color8(255, 215, 70), Color8(70, 130, 255),
		Color8(255, 255, 255), Color8(255, 120, 220),
	]
	var n := pal.size()
	var color_at := func(c: int, row: int, tt: float, fz: float, ff: float) -> Color:
		var vis := fz * ff
		var step := int(tt * 6.0)
		var col: Color = pal[posmod(c + row * 2 + step, n)]
		col.a = 0.12 + 0.34 * vis
		return col
	_tiled_skin(ci, vt, scroll, t, color_at, 6, 1.4, true, true)

## INFERNO : carreaux de lave pulsants + braises montantes (port de drawInfernoFloor).
static func _draw_inferno(ci: CanvasItem, vt: Dictionary, scroll: float, t: float) -> void:
	var color_at := func(c: int, row: int, tt: float, fz: float, ff: float) -> Color:
		var vis := fz * ff
		var molten := 0.5 + 0.5 * sin(tt * 3.0 + row * 0.5 + c * 0.8)
		var a := (0.08 + 0.30 * vis) * (0.6 + 0.4 * molten)
		return Color(1.0, (55.0 + 115.0 * molten) / 255.0, (20.0 + 25.0 * molten) / 255.0, a)
	_tiled_skin(ci, vt, scroll, t, color_at, 6, 1.4, true, true)
	# braises qui montent du sol (déterministes par index, défilement en profondeur)
	var far := C.DRAW_DISTANCE
	var emb := 24
	for i in emb:
		var zr := fmod(i * 977.0 + t * 260.0, far)
		var ff := _fogA(zr)
		if ff < 0.06:
			continue
		var wx := (posmod(i * 53, 100) / 50.0 - 1.0) * C.HALF_W * 0.9
		var rise := fmod(t * 0.6 + i * 0.37, 1.0)
		var wy := C.HALF_H - rise * C.HALF_H * 0.7
		var p := Persp.project(wx, wy, zr, vt)
		var r := maxf(0.5, 2.2 * p["scale"])
		var a := (0.5 * (1.0 - rise) + 0.2) * ff
		ci.draw_circle(Vector2(p["sx"], p["sy"]), r, Color(1.0, (150.0 + 60.0 * (1.0 - rise)) / 255.0, 60.0 / 255.0, a))

## STORM : grille sombre bleutée + éclairs périodiques synchro time (port de drawStormFloor).
static func _draw_storm(ci: CanvasItem, vt: Dictionary, scroll: float, t: float) -> void:
	var color_at := func(_c: int, _row: int, _t: float, fz: float, ff: float) -> Color:
		var vis := fz * ff
		return Color(70.0 / 255.0, 105.0 / 255.0, 180.0 / 255.0, 0.04 + 0.10 * vis)
	_tiled_skin(ci, vt, scroll, t, color_at, 6, 1.4, true, false)
	# éclair : double-flicker bref façon coup de foudre (front intense puis écho faible)
	var cyc := fmod(t, 2.3)
	var flash := 0.0
	if cyc < 0.10:
		flash = 1.0 - cyc / 0.10
	elif cyc > 0.16 and cyc < 0.24:
		flash = (1.0 - (cyc - 0.16) / 0.08) * 0.55
	if flash <= 0.02:
		return
	var sz := _screen_size(vt)
	# embrasement du couloir
	ci.draw_rect(Rect2(Vector2.ZERO, sz), Color(205.0 / 255.0, 225.0 / 255.0, 255.0 / 255.0, 0.16 * flash), true)
	# tracé de l'éclair (zig-zag déterministe par graine)
	var seed_i := floor(t / 2.3)
	var base_x: float = vt["cx"] + sin(seed_i * 12.9898) * sz.x * 0.28
	var top: float = float(vt.get("hudTop", 0.0))
	var bot: float = sz.y - float(vt.get("hudBot", 0.0))
	var segs := 9
	var pts := PackedVector2Array()
	pts.append(Vector2(base_x, top))
	for i in range(1, segs + 1):
		var ty := top + (bot - top) * (float(i) / segs)
		var dir := 1.0 if (i % 2) != 0 else -1.0
		var tx := base_x + sin(seed_i * 3.1 + i * 2.3) * sz.x * 0.06 * dir
		pts.append(Vector2(tx, ty))
	ci.draw_polyline(pts, Color(225.0 / 255.0, 238.0 / 255.0, 255.0 / 255.0, flash), 2.0)

## VOID : couloir assombri + champ d'étoiles épars défilant en profondeur (port de drawVoidField).
static func _draw_void(ci: CanvasItem, vt: Dictionary, scroll: float, t: float) -> void:
	var sz := _screen_size(vt)
	ci.draw_rect(Rect2(Vector2.ZERO, sz), Color(2.0 / 255.0, 3.0 / 255.0, 12.0 / 255.0, 0.34), true)  # assombrit l'espace
	var far := C.DRAW_DISTANCE
	var base := fmod(scroll, far)  # recyclage modulo → étoiles qui s'approchent sans fin
	var count := 90
	for i in count:
		# position stable de l'étoile (hash déterministe au lieu de Math.random)
		var x := (_hash(i * 1.1 + 0.5) * 2.0 - 1.0) * C.HALF_W * 1.6
		var y := (_hash(i * 2.3 + 7.0) * 2.0 - 1.0) * C.HALF_H * 1.6
		var z0 := _hash(i * 3.7 + 19.0) * far
		var zr := z0 - base
		if zr < 0.0:
			zr += far
		if zr < 2.0 or zr > far:
			continue
		var p := Persp.project(x, y, zr, vt)
		var tw := 0.6 + 0.4 * sin(t * 4.0 + x * 0.05 + y * 0.03)  # scintillement
		var a := (0.35 + 0.65 * _fade(zr)) * _fogA(zr) * tw
		if a < 0.02:
			continue
		var r := maxf(0.5, 2.1 * p["scale"])
		ci.draw_circle(Vector2(p["sx"], p["sy"]), r, Color(205.0 / 255.0, 222.0 / 255.0, 255.0 / 255.0, a))

# ---------------------------------------------------------------- API PUBLIQUE

## draw(ci, game, vt) — point d'entrée (port de drawThemeSkin).
## lightMode=="disco" → dancefloor ; sinon switch passage_theme : ice/void/inferno/casino/storm.
static func draw(ci: CanvasItem, game, vt: Dictionary) -> void:
	if vt.is_empty():
		return
	var scroll: float = game.playerZ
	var t: float = game.time
	if game.light_mode() == "disco":
		_draw_disco(ci, vt, scroll, t)
		return
	var theme = game.passage_theme()
	if theme == null:
		return
	match theme:
		"ice": _draw_ice(ci, vt, scroll, t)
		"void": _draw_void(ci, vt, scroll, t)
		"inferno": _draw_inferno(ci, vt, scroll, t)
		"casino": _draw_casino(ci, vt, scroll, t)
		"storm": _draw_storm(ci, vt, scroll, t)
		_: pass
