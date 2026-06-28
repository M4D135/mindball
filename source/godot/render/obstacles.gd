## obstacles.gd — Rendu FIDÈLE des obstacles / power-ups / aimants / boss, porté de
## web/src/render/renderer.ts (la RÉFÉRENCE visuelle). Pur statique : aucun état, aucune
## dépendance hors projection.gd + constants.gd. Appelé par main.gd._draw() par obstacle.
##
## Mapping renderer.ts -> ici :
##   drawDepthItems (dispatch)  -> draw_obstacle()
##   drawBoss                   -> _draw_boss()        (insecte-robot fil de fer 3D, 6 types + MASTER)
##   drawBumper                 -> _draw_bumper()       (anneaux néon orange pulsants)
##   drawGuillotine             -> _draw_guillotine()   (lame d'acier + hachure danger)
##   drawElectric               -> _draw_electric()     (barrière éclair crépitante)
##   drawCornerWall             -> _draw_corner()       (bloc de coin vert-cyan)
##   drawBreakable              -> _draw_breakable()    (brique ambrée/dorée, couleurs qui défilent, fissures)
##   drawRect                   -> _draw_rect()         (dalle grise/rouge générique, oshape)
##   drawMagnet                 -> draw_magnet()        (bobine + anneaux de champ)
##   drawPowerup + wire3D       -> draw_powerup()       (polyèdre fil de fer 3D tournant + label)
##   paddlePath                 -> shape_path()         (0=rect 1=rond 2=losange 3=triangle 4=étoile 5=hexa)
##   obsRectPath / projSnap     -> _obs_rect_pts() / _proj_snap()
##
## Note temps : renderer.ts anime sur `lastT` (horloge murale). On reproduit avec _now()
## (Time.get_ticks_msec) pour rester self-contained ; `t` (temps de jeu) ne sert qu'au
## clignotement électrique (sémantique de simulation, comme obstacleActive côté web).
extends RefCounted

const Persp := preload("res://render/projection.gd")
const C := preload("res://core/constants.gd")

# ----------------------------------------------------------------------------- utilitaires
static func _now() -> float:
	return float(Time.get_ticks_msec()) / 1000.0

## fade(zr) du web : courbe carrée (proche lumineux, loin TRÈS sombre).
static func _fade(zr: float) -> float:
	var tt := clampf(1.0 - zr / C.DRAW_DISTANCE, 0.0, 1.0)
	return tt * tt

## shade(c,k) : assombrit une couleur (conserve l'alpha).
static func _shade(c: Color, k: float) -> Color:
	return Color(c.r * k, c.g * k, c.b * k, c.a)

static func _ishape(o: Dictionary) -> int:
	var s = o.get("oshape")
	return int(s) if s != null else 0

## project simple -> {sx,sy,scale}.
static func _proj(x: float, y: float, zr: float, vt: Dictionary) -> Dictionary:
	return Persp.project(x, y, zr, vt)

## projSnap : si un bord touche la limite du MONDE (±HALF), on l'étend jusqu'au bord de la
## FRAME VISIBLE (±rhw/±rhh) — obstacles ancrés (guillotine/éclair/coin/dalle) collés au cadre.
static func _proj_snap(wx: float, wy: float, zr: float, vt: Dictionary) -> Dictionary:
	var ex := maxf(vt["rhw"], float(C.HALF_W))
	var ey := maxf(vt["rhh"], float(C.HALF_H))
	if wx <= -C.HALF_W + 2.0:
		wx = -ex
	elif wx >= C.HALF_W - 2.0:
		wx = ex
	if wy <= -C.HALF_H + 2.0:
		wy = -ey
	elif wy >= C.HALF_H - 2.0:
		wy = ey
	return Persp.project(wx, wy, zr, vt)

## Quad d'obstacle (obsRectPath) : 4 coins snapés au cadre -> PackedVector2Array.
static func _obs_rect_pts(cx: float, cy: float, w: float, h: float, zr: float, vt: Dictionary) -> PackedVector2Array:
	var a := _proj_snap(cx - w / 2.0, cy - h / 2.0, zr, vt)
	var b := _proj_snap(cx + w / 2.0, cy - h / 2.0, zr, vt)
	var c := _proj_snap(cx + w / 2.0, cy + h / 2.0, zr, vt)
	var d := _proj_snap(cx - w / 2.0, cy + h / 2.0, zr, vt)
	return PackedVector2Array([
		Vector2(a["sx"], a["sy"]), Vector2(b["sx"], b["sy"]),
		Vector2(c["sx"], c["sy"]), Vector2(d["sx"], d["sy"])])

## Points d'une forme paddlePath (écran), centrée (cx,cy), demi-tailles (hw,hh).
static func _shape_points(cx: float, cy: float, hw: float, hh: float, shape: int) -> PackedVector2Array:
	var pts := PackedVector2Array()
	match shape:
		1: # rond (approx ellipse 32 segments)
			var n := 32
			for i in range(n):
				var a := (float(i) / n) * TAU
				pts.append(Vector2(cx + cos(a) * hw, cy + sin(a) * hh))
		2: # losange
			pts.append(Vector2(cx, cy - hh)); pts.append(Vector2(cx + hw, cy))
			pts.append(Vector2(cx, cy + hh)); pts.append(Vector2(cx - hw, cy))
		3: # triangle
			pts.append(Vector2(cx, cy - hh)); pts.append(Vector2(cx + hw, cy + hh)); pts.append(Vector2(cx - hw, cy + hh))
		4: # étoile 5 branches
			for i in range(10):
				var a := -PI / 2.0 + i * PI / 5.0
				var r := 0.45 if (i % 2) == 1 else 1.0
				pts.append(Vector2(cx + cos(a) * hw * r, cy + sin(a) * hh * r))
		5: # hexagone
			for i in range(6):
				var a := -PI / 2.0 + i * PI / 3.0
				pts.append(Vector2(cx + cos(a) * hw, cy + sin(a) * hh))
		_: # rect (défaut)
			pts.append(Vector2(cx - hw, cy - hh)); pts.append(Vector2(cx + hw, cy - hh))
			pts.append(Vector2(cx + hw, cy + hh)); pts.append(Vector2(cx - hw, cy + hh))
	return pts

## Remplit un polygone par éventail depuis le centre -> gère les formes concaves (étoile).
static func _fill_fan(ci: CanvasItem, center: Vector2, pts: PackedVector2Array, color: Color) -> void:
	var n := pts.size()
	if n < 3:
		return
	var col := PackedColorArray([color])
	for i in range(n):
		var a := pts[i]
		var b := pts[(i + 1) % n]
		ci.draw_polygon(PackedVector2Array([center, a, b]), col)

## Contour fermé d'une liste de points.
static func _outline(ci: CanvasItem, pts: PackedVector2Array, color: Color, width: float) -> void:
	if pts.size() < 2:
		return
	var o := PackedVector2Array(pts)
	o.append(pts[0])
	ci.draw_polyline(o, color, width)

# ----------------------------------------------------------------------------- API publique : shape_path
## Trace la FORME paddlePath (0=rect 1=rond 2=losange 3=triangle 4=étoile 5=hexa).
## filled=true -> remplie (éventail) ; false -> contour de largeur `width`.
static func shape_path(ci: CanvasItem, cx: float, cy: float, hw: float, hh: float, shape: int, color: Color, filled: bool, width: float = 2.0) -> void:
	var pts := _shape_points(cx, cy, hw, hh, shape)
	if filled:
		_fill_fan(ci, Vector2(cx, cy), pts, color)
	else:
		_outline(ci, pts, color, width)

# ----------------------------------------------------------------------------- API publique : draw_obstacle
## Dispatch par type, modelé sur drawDepthItems. `center` = {x,y} (obstacle_center ou {paddle.x,o.y}
## si track) calculé par main.gd. `zr` = z - playerZ. base/acc = couleurs de thème.
static func draw_obstacle(ci: CanvasItem, o: Dictionary, center: Dictionary, zr: float, vt: Dictionary, base: Color, acc: Color, t: float) -> void:
	var cx := float(center["x"])
	var cy := float(center["y"])
	var w := float(o["w"])
	var h := float(o["h"])
	var shape := _ishape(o)
	if o.get("boss") != null:
		var hp := 1
		if o.get("hp") != null:
			hp = int(o["hp"])
		var hp0 := hp
		if o.get("hp0") != null:
			hp0 = int(o["hp0"])
		_draw_boss(ci, cx, cy, w, zr, vt, int(o["boss"]), hp, hp0)
		return
	var kind = o.get("kind")
	if kind == "bumper":
		_draw_bumper(ci, cx, cy, w, zr, vt)
	elif kind == "corner":
		_draw_corner(ci, cx, cy, w, h, zr, vt)
	elif kind == "guillotine":
		_draw_guillotine(ci, cx, cy, w, h, zr, vt)
	elif o.get("electric"):
		var on := true
		if o.get("blinkSpeed") != null:
			on = sin(float(o["blinkSpeed"]) * t) > 0.0
		_draw_electric(ci, cx, cy, w, h, zr, vt, on)
	elif o.get("hp") != null:
		_draw_breakable(ci, cx, cy, w, h, zr, vt, int(o["hp"]), o.get("drops") != null, shape)
	elif o.get("track"):
		_draw_rect(ci, cx, cy, w, h, zr, vt, Color8(210, 90, 90), shape)
	else:
		_draw_rect(ci, cx, cy, w, h, zr, vt, Color8(155, 158, 170), shape)
	# base/acc : réservés pour parité de signature (looks futurs teintables par thème).

# ----------------------------------------------------------------------------- dalle générique (drawRect)
static func _draw_rect(ci: CanvasItem, cx: float, cy: float, w: float, h: float, zr: float, vt: Dictionary, rgb: Color, shape: int) -> void:
	var k := 0.5 + 0.5 * _fade(zr)
	var color := _shade(rgb, k)
	if shape == 0:
		var pts := _obs_rect_pts(cx, cy, w, h, zr, vt)
		ci.draw_polygon(pts, PackedColorArray([color]))
		_outline(ci, pts, Color(1, 1, 1, 0.18 * k), 1.0)
		return
	var ce := _proj(cx, cy, zr, vt)
	var e := _proj(cx + w / 2.0, cy + h / 2.0, zr, vt)
	var hw := absf(e["sx"] - ce["sx"])
	var hh := absf(e["sy"] - ce["sy"])
	shape_path(ci, ce["sx"], ce["sy"], hw, hh, shape, color, true)
	shape_path(ci, ce["sx"], ce["sy"], hw, hh, shape, Color(1, 1, 1, 0.2 * k), false, 1.0)

# ----------------------------------------------------------------------------- brique cassable (drawBreakable)
static func _draw_breakable(ci: CanvasItem, cx: float, cy: float, w: float, h: float, zr: float, vt: Dictionary, hp: int, golden: bool, shape: int) -> void:
	var k := 0.5 + 0.5 * _fade(zr)
	var ce := _proj(cx, cy, zr, vt)
	var e := _proj(cx + w / 2.0, cy + h / 2.0, zr, vt)
	var hw := absf(e["sx"] - ce["sx"])
	var hh := absf(e["sy"] - ce["sy"])
	var cev := Vector2(ce["sx"], ce["sy"])
	# Palette néon Arkanoid qui DÉFILE (couleur déphasée par la position) ; les dégâts -> fissures + assombrissement.
	var hpcol := [Color8(235, 70, 70), Color8(255, 165, 40), Color8(80, 220, 255), Color8(120, 240, 120), Color8(220, 110, 255)]
	var now := _now()
	var idx := (int(now * 5.5) + int(round(cx * 0.02 + cy * 0.018))) % hpcol.size()
	idx = (idx + hpcol.size()) % hpcol.size()
	var dmg := 0.62 + 0.38 * clampf(float(hp) / 3.0, 0.0, 1.0)
	var col: Color = Color8(255, 200, 70) if golden else hpcol[idx]
	var fillc := _shade(col, k if golden else k * dmg)
	# Halo doré pulsant (briques qui lâchent un bonus) — contour épais translucide (le bloom global glow).
	if golden:
		var pul := 0.6 + 0.4 * sin(now * 6.0 + cx * 0.01)
		var glow := Color(1.0, 0.82, 0.31, 0.4 * pul * k)
		if shape == 0:
			_outline(ci, _obs_rect_pts(cx, cy, w, h, zr, vt), glow, maxf(2.0, hw * 0.12))
		else:
			shape_path(ci, cev.x, cev.y, hw, hh, shape, glow, false, maxf(2.0, hw * 0.12))
	# Remplissage : rect (shape 0) ancré au cadre ; sinon forme libre.
	if shape == 0:
		ci.draw_polygon(_obs_rect_pts(cx, cy, w, h, zr, vt), PackedColorArray([fillc]))
	else:
		_fill_fan(ci, cev, _shape_points(cev.x, cev.y, hw, hh, shape), fillc)
	# Contour.
	var oc: Color = Color(0.47, 0.31, 0.0, 0.7 * k) if golden else Color(1, 1, 1, 0.3 * k)
	if shape == 0:
		_outline(ci, _obs_rect_pts(cx, cy, w, h, zr, vt), oc, 1.0)
	else:
		shape_path(ci, cev.x, cev.y, hw, hh, shape, oc, false, 1.0)
	# Fissure quand endommagée.
	if hp <= 2:
		ci.draw_polyline(PackedVector2Array([
			Vector2(cev.x, cev.y - hh), Vector2(cev.x - hw * 0.2, cev.y), Vector2(cev.x + hw * 0.2, cev.y + hh)]),
			Color(0.16, 0.08, 0.0, 0.8 * k), 1.5)

# ----------------------------------------------------------------------------- bloc de coin (drawCornerWall)
static func _draw_corner(ci: CanvasItem, cx: float, cy: float, w: float, h: float, zr: float, vt: Dictionary) -> void:
	var k := 0.45 + 0.55 * _fade(zr) # plus lumineux qu'un solide gris
	var pts := _obs_rect_pts(cx, cy, w, h, zr, vt)
	ci.draw_polygon(pts, PackedColorArray([_shade(Color8(90, 230, 150), k)])) # vert-cyan néon plein
	_outline(ci, pts, Color(1, 1, 1, 0.5 * k), 2.0)

# ----------------------------------------------------------------------------- guillotine (drawGuillotine)
static func _draw_guillotine(ci: CanvasItem, cx: float, cy: float, w: float, h: float, zr: float, vt: Dictionary) -> void:
	var k := 0.5 + 0.5 * _fade(zr)
	var a := _proj_snap(cx - w / 2.0, cy - h / 2.0, zr, vt)
	var b := _proj_snap(cx + w / 2.0, cy - h / 2.0, zr, vt)
	var c := _proj_snap(cx + w / 2.0, cy + h / 2.0, zr, vt)
	var d := _proj_snap(cx - w / 2.0, cy + h / 2.0, zr, vt)
	var av := Vector2(a["sx"], a["sy"])
	var bv := Vector2(b["sx"], b["sy"])
	var cv := Vector2(c["sx"], c["sy"])
	var dv := Vector2(d["sx"], d["sy"])
	ci.draw_polygon(PackedVector2Array([av, bv, cv, dv]), PackedColorArray([_shade(Color8(175, 180, 190), k)])) # corps acier
	var edge := Color(1, 1, 1, 0.75 * k) # arêtes tranchantes
	ci.draw_line(av, bv, edge, 2.0)
	ci.draw_line(dv, cv, edge, 2.0)
	ci.draw_line((av + bv) / 2.0, (cv + dv) / 2.0, Color(1, 0.82, 0.16, 0.6 * k), 3.0) # hachure danger

# ----------------------------------------------------------------------------- barrière électrique (drawElectric)
static func _draw_electric(ci: CanvasItem, cx: float, cy: float, w: float, h: float, zr: float, vt: Dictionary, on: bool) -> void:
	var left := _proj_snap(cx - w / 2.0, cy, zr, vt)
	var right := _proj_snap(cx + w / 2.0, cy, zr, vt)
	var lv := Vector2(left["sx"], left["sy"])
	var rv := Vector2(right["sx"], right["sy"])
	var sc: float = _proj(0.0, 0.0, zr, vt)["scale"]
	var amp := maxf(2.0, h * 0.5 * sc)
	var f := _fade(zr)
	var node := Color(0.78, 0.78, 0.82, 0.5 + 0.5 * f)
	ci.draw_circle(lv, 5.0, node) # bornes
	ci.draw_circle(rv, 5.0, node)
	if not on:
		return
	var seg := 10
	var pts := PackedVector2Array()
	for i in range(seg + 1):
		var tt := float(i) / seg
		var sx := lv.x + (rv.x - lv.x) * tt
		var sy := lv.y + (rv.y - lv.y) * tt + (-amp if (i % 2) == 0 else amp)
		pts.append(Vector2(sx, sy))
	ci.draw_polyline(pts, Color(1, 1, 1, 0.6 + 0.4 * f), 2.0) # éclair en zig-zag

# ----------------------------------------------------------------------------- bumper (drawBumper)
static func _draw_bumper(ci: CanvasItem, cx: float, cy: float, w: float, zr: float, vt: Dictionary) -> void:
	var p := _proj(cx, cy, zr, vt)
	var r := maxf(4.0, (w / 2.0) * p["scale"])
	var ctr := Vector2(p["sx"], p["sy"])
	var pulse := 0.7 + 0.3 * sin(_now() * 8.0 + cx * 0.02)
	ci.draw_circle(ctr, r, Color(1.0, 0.55, 0.16, 0.9 * pulse), false, maxf(1.5, r * 0.14)) # anneau néon orange
	ci.draw_circle(ctr, r * 0.62, Color(1.0, 0.91, 0.73, 0.9), false, maxf(1.0, r * 0.08)) # anneau clair
	ci.draw_circle(ctr, r * 0.3, Color(1.0, 0.8, 0.51, pulse)) # cœur lumineux pulsant

# ----------------------------------------------------------------------------- boss insecte-robot (drawBoss)
## type 0..5 = scarabée/guêpe/araignée/mante/scorpion/libellule ; 6 = MASTER (couronne orange).
## Corps = 4 anneaux 3D reliés (fil de fer) ; pattes/ailes/pinces/dard/antennes selon le type ;
## yeux rouges ; cyan néon qui ROUGIT en perdant ses PV. + barre de vie projetée au-dessus.
static func _draw_boss(ci: CanvasItem, cx: float, cy: float, w: float, zr: float, vt: Dictionary, btype: int, hp: int, hp0: int) -> void:
	var R := w / 2.0          # demi-largeur MONDE
	var HZ := R * 0.7         # demi-profondeur z (le volume 3D)
	var cen := _proj(cx, cy, zr, vt)
	var sc: float = cen["scale"]
	if R * sc < 4.0:
		return
	var master := btype == 6
	var hurt := clampf(1.0 - float(hp) / maxf(1.0, float(hp0)), 0.0, 1.0)
	var col := Color((110.0 + 145.0 * hurt) / 255.0, (230.0 - 140.0 * hurt) / 255.0, (255.0 - 150.0 * hurt) / 255.0, 0.95)
	var lw := maxf(1.0, R * sc * 0.028)
	# point monde 3D -> écran (capture cx,cy,zr,vt par valeur dans la lambda).
	var pt := func(dx: float, dy: float, dz: float) -> Vector2:
		var pp := Persp.project(cx + dx, cy + dy, zr + dz, vt)
		return Vector2(pp["sx"], pp["sy"])
	var line := func(a: Vector2, b: Vector2) -> void:
		ci.draw_line(a, b, col, lw)
	# CORPS : 4 anneaux 3D (abdomen -> tête) [y, rx, rz].
	var segs := [Vector3(R * 0.95, 0.5, 0.5), Vector3(R * 0.3, 0.62, 0.72), Vector3(-R * 0.28, 0.5, 0.6), Vector3(-R * 0.72, 0.32, 0.4)]
	var N := 8
	var rings: Array = []
	for s in segs:
		var arr := PackedVector2Array()
		for i in range(N):
			var a := (float(i) / N) * TAU
			arr.append(pt.call(cos(a) * R * s.y, s.x, sin(a) * HZ * s.z))
		rings.append(arr)
	for r in rings:
		var poly := PackedVector2Array(r)
		poly.append(r[0])
		ci.draw_polyline(poly, col, lw)
	for i in range(N):
		for j in range(rings.size() - 1):
			line.call(rings[j][i], rings[j + 1][i]) # arêtes longitudinales
	# PATTES 3D (4 par côté pour l'araignée, sinon 3).
	var leg_n := 4 if btype == 2 else 3
	for s in [-1.0, 1.0]:
		for i in range(leg_n):
			var ly := R * 0.2 - i * R * 0.36
			var a := pt.call(s * R * 0.5, ly, 0.0)
			var b := pt.call(s * R * 1.0, ly + R * 0.1, HZ * 0.3)
			var c := pt.call(s * R * 1.3, ly + R * 0.7, HZ * 0.1)
			line.call(a, b)
			line.call(b, c)
	# AILES 3D (guêpe/libellule/master).
	if btype == 1 or btype == 5 or master:
		for s in [-1.0, 1.0]:
			var wa := pt.call(s * R * 0.4, -R * 0.2, 0.0)
			var wb := pt.call(s * R * 1.15, -R * 0.6, HZ)
			var wc := pt.call(s * R * 1.5, -R * 0.05, 0.0)
			var wd := pt.call(s * R * 0.95, R * 0.1, -HZ * 0.5)
			ci.draw_polyline(PackedVector2Array([wa, wb, wc, wd, wa]), col, lw)
	# PINCES 3D (mante/scorpion).
	if btype == 3 or btype == 4:
		for s in [-1.0, 1.0]:
			var pa := pt.call(s * R * 0.4, R * 0.8, HZ * 0.5)
			var pb := pt.call(s * R * 0.9, R * 1.0, HZ)
			var pc := pt.call(s * R * 0.7, R * 1.3, HZ * 0.7)
			line.call(pa, pb)
			line.call(pb, pc)
	# DARD (guêpe/scorpion).
	if btype == 1 or btype == 4:
		line.call(pt.call(0.0, R * 1.05, 0.0), pt.call(0.0, R * 1.4, 0.0))
	# ANTENNES.
	for s in [-1.0, 1.0]:
		line.call(pt.call(s * R * 0.12, -R * 0.85, HZ * 0.3), pt.call(s * R * 0.35, -R * 1.2, HZ * 0.5))
	# MASTER : couronne orange.
	if master:
		var crown := Color(1.0, 0.67, 0.16, 1.0)
		for i in range(-2, 3):
			ci.draw_line(pt.call(i * R * 0.18, -R * 0.85, 0.0), pt.call(i * R * 0.18, -R * 1.25, 0.0), crown, lw)
	# YEUX rouges.
	var eye_col := Color(1.0, 55.0 / 255.0, 42.0 / 255.0, 1.0)
	var eye_n := 4 if btype == 2 else 2
	for i in range(eye_n):
		var e := pt.call((-(eye_n - 1) / 2.0 + i) * R * 0.18, -R * 0.7, HZ * 0.5)
		ci.draw_circle(e, maxf(2.0, R * sc * 0.05), eye_col)
	# BARRE DE VIE projetée au-dessus du corps (drawBossBar -> ancrée au boss en monde).
	if hp0 > 0:
		var bar := _proj(cx, cy - R * 1.7, zr, vt)
		var frac := clampf(float(hp) / float(hp0), 0.0, 1.0)
		var bw := w * 0.9 * sc
		var bh := maxf(3.0, 6.0 * sc)
		var bx := float(bar["sx"]) - bw / 2.0
		var by := float(bar["sy"])
		ci.draw_rect(Rect2(bx, by, bw, bh), Color(0.2, 0.0, 0.0, 0.7), true)
		var fillc: Color = Color(1.0, 0.6, 0.15) if master else Color(1.0, 0.25, 0.25)
		ci.draw_rect(Rect2(bx, by, bw * frac, bh), fillc, true)
		ci.draw_rect(Rect2(bx, by, bw, bh), Color(1, 1, 1, 0.5), false, 1.0)

# ----------------------------------------------------------------------------- aimant (drawMagnet)
## Bobine pulsante sur une paroi + anneaux de champ vers l'intérieur (signale l'attraction).
static func draw_magnet(ci: CanvasItem, m: Dictionary, zr: float, vt: Dictionary, t: float) -> void:
	var k := 0.4 + 0.6 * _fade(zr)
	var now := _now()
	var pulse := 0.5 + 0.5 * sin(now * 3.5 + float(m["z"]) * 0.01)
	var side := int(m["side"])
	var wx := 0.0
	var wy := 0.0
	var dx := 0.0
	var dy := 0.0
	if side == 0:
		wx = -C.HALF_W; dx = 1.0
	elif side == 1:
		wx = C.HALF_W; dx = -1.0
	elif side == 2:
		wy = -C.HALF_H; dy = 1.0
	else:
		wy = C.HALF_H; dy = -1.0
	var a := _proj(wx, wy, zr, vt)
	var ref := _proj(wx + dx * 90.0, wy + dy * 90.0, zr, vt)
	var ac := Vector2(a["sx"], a["sy"])
	var rc := Vector2(ref["sx"], ref["sy"])
	var sz := maxf(7.0, ac.distance_to(rc))
	var u := (rc - ac) / sz # direction intérieure (unitaire écran)
	# halo pulsant (pôles N/S rouge<->cyan).
	ci.draw_circle(ac, sz * 0.8, Color((110.0 + 140.0 * pulse) / 255.0, (150.0 - 30.0 * pulse) / 255.0, (255.0 - 150.0 * pulse) / 255.0, 0.4 * k))
	# bobine : anneaux concentriques.
	for i in range(1, 4):
		ci.draw_circle(ac, sz * 0.2 * i, Color(0.88, 0.93, 1.0, 0.7 * k), false, maxf(1.0, sz * 0.08))
	# anneaux de CHAMP vers l'intérieur (arcs).
	var ang := atan2(u.y, u.x)
	var fc := Color(0.51, 0.84, 1.0, 0.5 * k * (0.4 + 0.6 * pulse))
	for i in range(1, 4):
		var ctr := ac + u * sz * 0.55 * i
		var rr := sz * (0.5 + 0.18 * i)
		ci.draw_arc(ctr, rr, ang + 1.9, ang - 1.9, 18, fc, 2.0)
	# t : réservé pour parité de signature (le pulse suit l'horloge murale comme le web).

# ----------------------------------------------------------------------------- polyèdre fil de fer 3D (wire3D)
static func _wire3d(ci: CanvasItem, cx: float, cy: float, zr: float, vt: Dictionary, ws: float, shape: String, color: Color, rot: float) -> void:
	var V: Array = []
	var E: Array = []
	match shape:
		"cube":
			V = [Vector3(-1, -1, -1), Vector3(1, -1, -1), Vector3(1, 1, -1), Vector3(-1, 1, -1),
				Vector3(-1, -1, 1), Vector3(1, -1, 1), Vector3(1, 1, 1), Vector3(-1, 1, 1)]
			E = [[0, 1], [1, 2], [2, 3], [3, 0], [4, 5], [5, 6], [6, 7], [7, 4], [0, 4], [1, 5], [2, 6], [3, 7]]
		"tetra":
			V = [Vector3(0, -1, 0), Vector3(-0.94, 0.5, -0.54), Vector3(0.94, 0.5, -0.54), Vector3(0, 0.5, 1.08)]
			E = [[0, 1], [0, 2], [0, 3], [1, 2], [2, 3], [3, 1]]
		_: # octa (défaut)
			V = [Vector3(0, -1, 0), Vector3(0, 1, 0), Vector3(-1, 0, 0), Vector3(1, 0, 0), Vector3(0, 0, -1), Vector3(0, 0, 1)]
			E = [[0, 2], [0, 3], [0, 4], [0, 5], [1, 2], [1, 3], [1, 4], [1, 5], [2, 4], [4, 3], [3, 5], [5, 2]]
	var cc := cos(rot)
	var ss := sin(rot)
	var proj: Array = []
	for v in V:
		var rx: float = v.x * cc - v.z * ss # rotation autour de Y
		var rz: float = v.x * ss + v.z * cc
		proj.append(Persp.project(cx + rx * ws, cy + v.y * ws, zr + rz * ws, vt))
	var sc: float = Persp.project(cx, cy, zr, vt)["scale"]
	var lw := maxf(1.0, ws * sc * 0.08)
	for e in E:
		var a = proj[e[0]]
		var b = proj[e[1]]
		ci.draw_line(Vector2(a["sx"], a["sy"]), Vector2(b["sx"], b["sy"]), color, lw)

# ----------------------------------------------------------------------------- power-up (drawPowerup)
static func _pw_shape(kind: String) -> String:
	match kind:
		"bigger", "glue", "twin", "shield": return "cube"
		"smaller", "fast", "fog": return "tetra"
		_: return "octa" # life/slow/multi/pierce/x2
static func _pw_color(kind: String, f: float) -> Color:
	match kind:
		"life": return Color(1.0, 220.0 / 255.0, 80.0 / 255.0, f)
		"bigger": return Color(120.0 / 255.0, 230.0 / 255.0, 140.0 / 255.0, f)
		"smaller": return Color(1.0, 120.0 / 255.0, 120.0 / 255.0, f)
		"glue": return Color(185.0 / 255.0, 165.0 / 255.0, 1.0, f)
		"slow": return Color(120.0 / 255.0, 210.0 / 255.0, 240.0 / 255.0, f)
		"multi": return Color(1.0, 1.0, 1.0, f)
		"twin": return Color(1.0, 170.0 / 255.0, 70.0 / 255.0, f)
		"pierce": return Color(1.0, 150.0 / 255.0, 40.0 / 255.0, f)
		"shield": return Color(120.0 / 255.0, 200.0 / 255.0, 1.0, f)
		"x2": return Color(1.0, 230.0 / 255.0, 90.0 / 255.0, f)
		"fast": return Color(1.0, 80.0 / 255.0, 80.0 / 255.0, f)
		"fog": return Color(190.0 / 255.0, 120.0 / 255.0, 230.0 / 255.0, f)
	return Color(0.5, 1.0, 0.6, f)
static func _pw_label(kind: String) -> String:
	match kind:
		"life": return "L"
		"bigger": return "+"
		"smaller": return "-"
		"glue": return "G"
		"slow": return "S"
		"multi": return "M"
		"twin": return "T"
		"pierce": return "P"
		"shield": return "B"
		"x2": return "x2"
		"fast": return ">"
		"fog": return "~"
	return "?"

## Polyèdre fil de fer 3D tournant + lettre + anneau d'AVERTISSEMENT rouge pour les malus.
static func draw_powerup(ci: CanvasItem, pw: Dictionary, zr: float, vt: Dictionary, font: Font = null) -> void:
	var x := float(pw["x"])
	var y := float(pw["y"])
	var kind := str(pw["kind"])
	var p := _proj(x, y, zr, vt)
	var f := 0.45 + 0.55 * _fade(zr)
	var col := _pw_color(kind, f)
	var now := _now()
	_wire3d(ci, x, y, zr, vt, 24.0, _pw_shape(kind), col, now * 2.2 + x * 0.01)
	var r := maxf(6.0, 16.0 * p["scale"])
	var pcen := Vector2(p["sx"], p["sy"])
	var malus := kind == "smaller" or kind == "fast" or kind == "fog" # à ÉVITER
	if malus:
		var pul := 0.5 + 0.5 * sin(now * 8.0 + x * 0.02)
		ci.draw_circle(pcen, r * 1.7, Color(1.0, 70.0 / 255.0, 70.0 / 255.0, (0.4 + 0.4 * pul) * f), false, maxf(1.0, r * 0.14))
	if font != null:
		var label := _pw_label(kind)
		var fsz := int(maxf(8.0, r))
		var tw := font.get_string_size(label, HORIZONTAL_ALIGNMENT_LEFT, -1, fsz).x
		ci.draw_string(font, Vector2(pcen.x - tw / 2.0, pcen.y + fsz * 0.35), label, HORIZONTAL_ALIGNMENT_LEFT, -1, fsz, col)
