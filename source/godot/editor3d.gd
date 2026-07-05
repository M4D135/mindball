## editor3d.gd — COUCHE 3D LIVE de l'éditeur (gizmos dans le couloir + placement au tap).
## Node3D enfant de main3d. On reste dans la VUE DE JEU (caméra droite) ; on avance/recule dans le
## couloir (scrub playerZ, piloté par les boutons maintien du HUD) et on place murs/obstacles/loots/
## aimants sur un PLAN DE CONSTRUCTION situé BUILD_AHEAD devant le joueur. Le tap fixe X/Y sur ce plan,
## le Z vient du scrub. Un mur se pose plein puis se creuse en glissant (rubber-band → resize_gate_hole).
## Ce script ne mute JAMAIS le core : il lit l'état de level_editor.gd et appelle ses méthodes.
extends Node3D

const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")

const S := 0.01                 # même échelle monde→scène que main3d (_p3)
const BUILD_AHEAD := 820.0      # profondeur du plan de construction devant le joueur
const SCRUB_SPEED := 1500.0     # vitesse de défilement (maintien) dans le couloir
const SCRUB_FAST := 3.0         # multiplicateur "Rapide"
const Z_NUDGE_SPEED := 700.0    # vitesse de déplacement en PROFONDEUR de l'objet sélectionné (maintien)
# --- GRILLE (placement type Minecraft : on tape une CASE → robuste, identique sur tout appareil) ---
const ZSTEP := 300.0            # granularité de profondeur (snap Z)
var GCOLS: int = C.EDITOR_GCOLS
var GROWS: int = C.EDITOR_GROWS

func _cell_w() -> float: return 2.0 * float(C.HALF_W) / float(GCOLS)
func _cell_h() -> float: return 2.0 * float(C.HALF_H) / float(GROWS)

## Aligne (x,y) monde sur le CENTRE de la case de grille contenante.
func _snap_xy(x: float, y: float) -> Vector2:
	var cw := _cell_w()
	var ch := _cell_h()
	var ci := clampi(int(floor((x + float(C.HALF_W)) / cw)), 0, GCOLS - 1)
	var ri := clampi(int(floor((y + float(C.HALF_H)) / ch)), 0, GROWS - 1)
	return Vector2(-float(C.HALF_W) + (float(ci) + 0.5) * cw, -float(C.HALF_H) + (float(ri) + 0.5) * ch)

func _snap_z(z: float) -> float:
	return round(z / ZSTEP) * ZSTEP
const PICK_PX := 76.0           # rayon de sélection à l'écran (px), large pour les doigts sur iPad
const NEAR_EDIT := 950.0        # un mur est « éditable » s'il est à moins de ça du plan de construction
const DRAWZ := 60000.0                  # horizon ÉDITEUR = tout le niveau (picking/gizmos/fantôme)

var host                        # main3d (Node3D) : possède cam, game
var editor                      # LevelEditorOverlay : état + mutations du pack

var _gizmoLines: MeshInstance3D
var _gizmoFills: MeshInstance3D
var _lineMat: StandardMaterial3D
var _fillMat: StandardMaterial3D

# accumulateurs de gizmos (reconstruits chaque frame)
var _lv := PackedVector3Array()
var _lc := PackedColorArray()
var _fv := PackedVector3Array()
var _fc := PackedColorArray()

# état du geste tactile courant
var _drag := false
var _dragMode := ""             # "move" (déplacer, tout type) · "carve" (creuser le trou d'un mur neuf)
var _carveStart := Vector2.ZERO # coin de départ du rubber-band (coords monde x,y)
var _grabOffset := Vector2.ZERO # écart doigt↔centre de l'objet à la prise (déplacement sans saut)
# --- PEINTURE (outil Cube) : glisser = un cube par CASE traversée, 1 seul undo par session ---
var _paintLast := Vector2i(-9999, -9999)
# --- MARQUEE (multi-sélection) : drag sur du vide en mode Sélection = rectangle qui capture un GROUPE ---
var _marqueePending := false
var _marquee := false
var _marqueeStart := Vector2.ZERO
var _marqueeEnd := Vector2.ZERO
# --- POIGNÉES (gizmo) : redimensionner en tirant un coin, déplacer par le centre (mode Sélection) ---
const HANDLE_HS := 68.0         # demi-taille visuelle d'une poignée (unités monde)
var _gizmoCorner := Vector2.ZERO # signe du coin tiré (±1,±1) ; (0,0) = poignée centrale (déplacement)
var _gizmoOpp := Vector2.ZERO    # coin OPPOSÉ (fixe) pendant le redimensionnement, en coords monde
# --- MULTITOUCH : 2 doigts = pinch (agrandir/rétrécir) + rotation (tourner) ---
var _pts := {}                  # doigts actifs (index → position écran)
var _gesture := false
var _g_dist0 := 1.0             # distance entre doigts au début du geste
var _g_ang0 := 0.0             # angle entre doigts au début
var _g_w0 := 0.0
var _g_h0 := 0.0
var _g_rot0 := 0.0
var _g_kind := ""
var _g_mid0 := Vector2.ZERO
var _g_world_mid0 := Vector2.ZERO
var _g_center0 := Vector2.ZERO
var _pulse := 0.0

func setup(h, ed) -> void:
	host = h
	editor = ed

func _ready() -> void:
	_lineMat = StandardMaterial3D.new()
	_lineMat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_lineMat.vertex_color_use_as_albedo = true
	_lineMat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	_lineMat.no_depth_test = true
	_lineMat.cull_mode = BaseMaterial3D.CULL_DISABLED
	_fillMat = StandardMaterial3D.new()
	_fillMat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_fillMat.vertex_color_use_as_albedo = true
	_fillMat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	_fillMat.no_depth_test = true
	_fillMat.cull_mode = BaseMaterial3D.CULL_DISABLED
	_gizmoFills = MeshInstance3D.new()
	_gizmoFills.material_override = _fillMat
	add_child(_gizmoFills)
	_gizmoLines = MeshInstance3D.new()
	_gizmoLines.material_override = _lineMat
	add_child(_gizmoLines)

func _active() -> bool:
	return editor != null and editor.active and host != null and host.game != null and host.cam != null

# ------------------------------------------------------------------- boucle (appelée par main3d)
func update(dt: float) -> void:
	visible = _active()
	if not _active():
		_gizmoLines.mesh = null
		_gizmoFills.mesh = null
		return
	_pulse += dt
	var g = host.game
	var dir: int = editor.scrub_dir if editor.scrub_dir != 0 else editor.scrub_key
	if dir != 0:
		var spd := SCRUB_SPEED * (SCRUB_FAST if editor.scrub_fast else 1.0)
		g.playerZ = clampf(g.playerZ + float(dir) * spd * dt, 0.0, maxf(0.0, g.editor_span() - 100.0))
	# déplacement EN PROFONDEUR de la sélection (boutons ◀ Reculer / Avancer ▶ de l'inspecteur, maintien)
	if editor.z_nudge_dir != 0 and editor.selected_entity() != null:
		var zs := Z_NUDGE_SPEED * (SCRUB_FAST if editor.scrub_fast else 1.0)
		editor.nudge_selected_z(float(editor.z_nudge_dir) * zs * dt)
	editor.set_depth_readout(g.playerZ + BUILD_AHEAD)
	_rebuild_gizmos()

# ------------------------------------------------------------------- input (appelé par main3d)
## Retourne true si l'événement a été consommé par l'éditeur (placement/sélection/drag).
func handle_touch(event: InputEvent) -> bool:
	if not _active():
		return false
	if event is InputEventScreenTouch:
		if event.pressed:
			# EN MODE OUTIL (Mur/Obstacle/…) : aucun geste 2 doigts → on REPART PROPRE à chaque tap.
			# Bulletproof contre les « doigts fantômes » (release manqué par iOS) qui bloquaient le placement.
			if editor.tool() != "select":
				_pts.clear()
				_gesture = false
			_pts[event.index] = event.position
			if editor.tool() == "select" and _pts.size() >= 2 and editor.selected_entity() != null:
				_begin_gesture()          # 2 doigts sur une sélection → pinch/rotation
			elif not _gesture:
				_on_press(event.position)   # tout tap qui n'est pas un 2e doigt de geste → placer/sélectionner
		else:
			_pts.erase(event.index)
			if _pts.size() < 2:
				_gesture = false
			if _pts.is_empty():
				if _marquee:
					_finish_marquee()
				_marqueePending = false
				_marquee = false
				_drag = false
				_dragMode = ""
				editor.end_paint()
		return true
	elif event is InputEventScreenDrag:
		if _pts.has(event.index):
			_pts[event.index] = event.position
		if _gesture and _pts.size() >= 2:
			_update_gesture()
		elif _drag and not _gesture:
			_on_drag(event.position)
		elif _marqueePending and _pts.size() <= 1:
			_marqueeEnd = event.position
			if not _marquee and _marqueeStart.distance_to(_marqueeEnd) > 18.0:
				_marquee = true   # le glisser confirme le rectangle de sélection
		elif editor.tool() == "cube" and _pts.size() == 1:
			_paint_drag(event.position)   # PEINTURE : un cube par case traversée
		elif editor.tool() == "erase" and _pts.size() == 1:
			var eh := _hit_test_small(event.position)   # GOMMAGE continu
			if eh["kind"] != "":
				editor.erase_element(int(eh["level"]), String(eh["kind"]), String(eh["id"]))
		return true
	elif event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT:
		if event.device == -1:
			return true   # souris ÉMULÉE depuis le tactile (iOS) : le tap est DÉJÀ traité via ScreenTouch → sinon DOUBLE pose
		if event.pressed:
			_on_press(event.position)
		else:
			if _marquee:
				_finish_marquee()
			_marqueePending = false
			_marquee = false
			_drag = false
			_dragMode = ""
			editor.end_paint()
		return true
	elif event is InputEventMouseMotion and (event.button_mask & MOUSE_BUTTON_MASK_LEFT) != 0:
		if event.device == -1:
			return true   # motion émulée du tactile : déjà traitée via ScreenDrag
		if _drag:
			_on_drag(event.position)
		elif _marqueePending:
			_marqueeEnd = event.position
			if not _marquee and _marqueeStart.distance_to(_marqueeEnd) > 18.0:
				_marquee = true
		elif editor.tool() == "cube":
			_paint_drag(event.position)
		return true
	return false

## PEINTURE : pose un cube dans chaque nouvelle CASE de grille traversée par le doigt (dedupe la dernière).
func _paint_drag(pos: Vector2) -> void:
	var wp := _screen_to_build(pos)
	var s := _snap_xy(wp.x, wp.y)
	var cell := Vector2i(int(round(s.x)), int(round(s.y)))
	if cell == _paintLast:
		return
	_paintLast = cell
	editor.place_at(_snap_z(wp.z), s.x, s.y)

## Fin du rectangle de sélection : capture tous les petits éléments (cubes/loots/aimants) du niveau
## courant dont la projection écran tombe dans le rectangle → multi-sélection de groupe.
func _finish_marquee() -> void:
	var r := Rect2(_marqueeStart, Vector2.ZERO).expand(_marqueeEnd)
	if r.size.x < 24.0 and r.size.y < 24.0:
		return
	var li: int = editor.level_index()
	var base: float = host.game.editor_level_base(li)
	var lvl = editor.pack["levels"][li]
	var sels: Array = []
	for pair in [["obstacle", "obstacles"], ["loot", "powerups"], ["magnet", "magnets"]]:
		for e in lvl[pair[1]]:
			var zr: float = (base + float(e["z"])) - float(host.game.playerZ)
			if zr < -100.0 or zr > DRAWZ:
				continue
			var xy: Vector2 = _magnet_xy(e) if String(pair[0]) == "magnet" else Vector2(float(e["x"]) * _kx(), float(e["y"]))
			var sp: Vector2 = host.cam.unproject_position(_pl(xy.x, xy.y, zr))
			if r.has_point(sp):
				sels.append({"kind": String(pair[0]), "id": String(e["id"])})
	if sels.size() > 0:
		editor.set_multi_selection(sels)

## Début d'un geste 2 doigts : capture la distance/angle initiaux + taille/rotation de la sélection.
func _begin_gesture() -> void:
	var e0 = editor.selected_entity()
	if e0 != null and bool(e0.get("locked", false)):
		return   # VERROUILLÉ : pas de pinch/rotation au doigt
	editor.push_undo()   # 1 pas d'annulation pour tout le pinch/rotation
	_gesture = true
	_drag = false
	_dragMode = ""
	var e = editor.selected_entity()
	if e == null:
		return
	var arr: Array = _pts.values()
	var a: Vector2 = arr[0]
	var b: Vector2 = arr[1]
	_g_dist0 = maxf(a.distance_to(b), 1.0)
	_g_ang0 = (b - a).angle()
	_g_mid0 = (a + b) * 0.5
	_g_kind = String(editor._selection["kind"])
	_g_rot0 = 0.0
	_g_center0 = _entity_xy(e)
	var mw0 := _screen_to_plane(_g_mid0, _entity_zr(e))
	_g_world_mid0 = Vector2(mw0.x, mw0.y)
	if _g_kind == "obstacle":
		_g_w0 = float(e["w"]); _g_h0 = float(e["h"]); _g_rot0 = float(e.get("angle", 0.0))
	elif _g_kind == "gate":
		var hi: int = editor.hole_sel()
		var holes: Array = e["holes"]
		if hi >= 0 and hi < holes.size():
			_g_w0 = float(holes[hi]["w"]); _g_h0 = float(holes[hi]["h"]); _g_rot0 = float(holes[hi].get("rot", 0.0))
		else:
			_g_w0 = float(e["w"]); _g_h0 = float(e["h"])

## Pinch = échelle (agrandir/rétrécir) ; twist = rotation (obstacles). L'ouverture d'un mur : échelle seule.
func _update_gesture() -> void:
	var arr: Array = _pts.values()
	var a: Vector2 = arr[0]
	var b: Vector2 = arr[1]
	var e = editor.selected_entity()
	if e == null:
		return
	var scale: float = clampf(maxf(a.distance_to(b), 1.0) / _g_dist0, 0.2, 6.0)
	var drot: float = rad_to_deg((b - a).angle() - _g_ang0)
	var mid := (a + b) * 0.5
	var mw := _screen_to_plane(mid, _entity_zr(e))
	var center := _g_center0 + (Vector2(mw.x, mw.y) - _g_world_mid0)
	if _g_kind == "obstacle":
		editor.set_obstacle_size(_g_w0 * scale, _g_h0 * scale)
		editor.set_obstacle_angle(_g_rot0 + drot)
		editor.move_selected_world(center.x, center.y)
	elif _g_kind == "gate":
		var hi: int = editor.hole_sel()
		var holes: Array = e["holes"]
		if hi >= 0 and hi < holes.size():
			editor.set_hole_size(_g_w0 * scale, _g_h0 * scale)
			holes[hi]["rot"] = fmod(_g_rot0 + drot + 540.0, 360.0) - 180.0   # TWIST 2 doigts = rotation du trou
			editor.move_selected_world(center.x, center.y)
		else:
			editor.set_gate_size(_g_w0 * scale, _g_h0 * scale)
			editor.set_gate_position(center.x, center.y)

func _on_press(pos: Vector2) -> void:
	# PIPETTE armée : ce tap ÉCHANTILLONNE la couleur de l'élément touché (n'importe quel outil actif),
	# sans changer la sélection ni poser quoi que ce soit.
	if editor.pipette_active():
		var ps := _hit_test_small(pos)
		if ps["kind"] != "":
			editor.pipette_pick(int(ps["level"]), String(ps["kind"]), String(ps["id"]))
			return
		var pg := _hit_test_gate(pos)
		if pg["kind"] == "gate":
			editor.pipette_pick(int(pg["level"]), "gate", String(pg["id"]))
			return
		editor.pipette_cancel()
		return
	# OUTILS DE PLACEMENT (Mur/Obstacle/Loot/Aimant) : on POSE TOUJOURS, sans JAMAIS attraper un objet
	# existant sous le doigt. C'était LE bug « il pose pas le mur » : taper près d'un loot/obstacle le
	# sélectionnait (inspecteur) au lieu de poser. Le hit-test n'a lieu qu'en mode Sélection.
	var tool: String = editor.tool()
	# OUTIL OUVERTURE : ajoute un trou sur le MUR le plus proche, à l'endroit tapé (ne marche que sur un mur).
	if tool == "hole":
		var gw := _hit_test_gate(pos)
		if gw["kind"] == "gate":
			var g := _pack_gate(int(gw["level"]), String(gw["id"]))
			if not g.is_empty():
				var zr: float = (host.game.editor_level_base(int(gw["level"])) + float(g["z"])) - float(host.game.playerZ)
				var w := _screen_to_plane(pos, zr)
				var s := _snap_xy(w.x, w.y)   # trou aligné sur une CASE de la grille
				editor.add_hole_to_gate(int(gw["level"]), String(gw["id"]), s.x, s.y, _cell_w() * 0.5, _cell_h() * 0.5, float(g["z"]))
		else:
			editor.set_status("Aucun mur DEVANT toi — avance vers le mur a percer")   # fini le no-op silencieux
		return
	# GOMME : efface le petit élément sous le doigt (glisser = gommage continu, 1 seul undo).
	if tool == "erase":
		var eh := _hit_test_small(pos)
		if eh["kind"] != "":
			editor.erase_element(int(eh["level"]), String(eh["kind"]), String(eh["id"]))
		return
	# AUTRES OUTILS DE PLACEMENT (Cube/Mur/Loot/Aimant) : on POSE TOUJOURS, aligné sur la GRILLE.
	if tool != "select":
		var wp := _screen_to_build(pos)
		var sxy := _snap_xy(wp.x, wp.y)
		if tool == "cube":
			editor.begin_paint()   # session de PEINTURE : glisser posera un cube par case (1 seul undo)
			_paintLast = Vector2i(int(round(sxy.x)), int(round(sxy.y)))
		editor.place_at(_snap_z(wp.z), sxy.x, sxy.y)
		return
	# POIGNÉES : si un élément est déjà sélectionné, un tap sur une poignée = redimension (coin) / déplacement (centre).
	if _try_grab_handle(pos):
		return
	# OUTIL SÉLECTION : sélectionner / déplacer. NE PERCE JAMAIS (les trous se font avec l'outil Ouverture).
	var small := _hit_test_small(pos)
	if small["kind"] != "":
		var in_group := false
		if editor.multi_active():
			for s in editor.multi_selection():
				if String(s["id"]) == String(small["id"]) and String(s["kind"]) == String(small["kind"]):
					in_group = true
					break
		if in_group:
			editor.set_primary_in_group(String(small["kind"]), String(small["id"]))
			_begin_move(pos)   # saisir un membre = déplacer le GROUPE (delta appliqué à tous)
		else:
			editor.set_selection(small["level"], small["kind"], small["id"])
			_begin_move(pos)
		return
	var gh := _hit_test_gate(pos)
	if gh["kind"] == "gate":
		editor.set_selection(gh["level"], "gate", gh["id"])
		var g0 = editor.selected_gate()
		if g0 != null:
			var w0 := _screen_to_plane(pos, _entity_zr(g0))
			var i0 := _opening_at(g0, w0.x / _kx(), w0.y)
			if i0 >= 0:
				editor.set_hole_sel(i0)
				_begin_move(pos)   # tap SUR une ouverture → la déplacer
				return
		# tap simple sur un mur : arme aussi un MARQUEE potentiel (glisser = multi-sélection devant le mur)
		_marqueePending = true
		_marqueeStart = pos
		_marqueeEnd = pos
		return
	editor.clear_selection()   # rien sous le doigt = désélectionner
	_marqueePending = true      # ... et glisser depuis le vide = MARQUEE (multi-sélection)
	_marqueeStart = pos
	_marqueeEnd = pos

## Le mur (dict du pack) par niveau + id, ou Dictionary vide si introuvable.
func _pack_gate(li: int, gid: String) -> Dictionary:
	if li < 0 or li >= editor.pack["levels"].size():
		return {}
	for g in editor.pack["levels"][li]["gates"]:
		if String(g["id"]) == gid:
			return g
	return {}

## Index de l'ouverture (statique) contenant le point monde, marge de préhension incluse ; -1 sinon.
func _opening_at(g, wx: float, wy: float) -> int:
	var holes: Array = g["holes"]
	var best := -1
	var bestd := 1e9
	for i in range(holes.size()):
		var h = holes[i]
		if absf(wx - float(h["x"])) <= float(h["w"]) * 0.5 + 22.0 and absf(wy - float(h["y"])) <= float(h["h"]) * 0.5 + 22.0:
			var d := absf(wx - float(h["x"])) + absf(wy - float(h["y"]))
			if d < bestd:
				bestd = d; best = i
	return best

## Teste un tap contre les poignées de la sélection. Si touché : démarre un drag "handle" et renvoie true.
func _try_grab_handle(pos: Vector2) -> bool:
	var e0 = editor.selected_entity()
	if e0 != null and bool(e0.get("locked", false)):
		return false   # VERROUILLÉ : pas de poignées
	var r := _sel_rect()
	if not r.get("ok", false):
		return false
	var cx: float = r["cx"]; var cy: float = r["cy"]; var hw: float = r["hw"]; var hh: float = r["hh"]; var zr: float = r["zr"]
	var cam: Camera3D = host.cam
	# coins d'abord (redimension), puis centre (déplacement)
	for sx in [-1.0, 1.0]:
		for sy in [-1.0, 1.0]:
			var sp := cam.unproject_position(_pl(cx + sx * hw, cy + sy * hh, zr))
			if sp.distance_to(pos) <= PICK_PX:
				editor.push_undo()
				_drag = true; _dragMode = "handle"
				_gizmoCorner = Vector2(sx, sy)
				_gizmoOpp = Vector2(cx - sx * hw, cy - sy * hh)   # coin opposé = point fixe
				return true
	var spc := cam.unproject_position(_pl(cx, cy, zr))
	if spc.distance_to(pos) <= PICK_PX:
		editor.push_undo()
		_drag = true; _dragMode = "handle"
		_gizmoCorner = Vector2.ZERO   # centre = déplacement
		var f := _screen_to_plane(pos, zr)
		_grabOffset = Vector2(cx, cy) - Vector2(f.x, f.y)
		return true
	return false

## Prépare un déplacement de la sélection avec offset de préhension (le centre ne saute pas au doigt).
func _begin_move(pos: Vector2) -> void:
	var e0 = editor.selected_entity()
	if e0 != null and bool(e0.get("locked", false)):
		return   # VERROUILLÉ : sélectionnable (inspecteur) mais pas déplaçable au doigt
	editor.push_undo()   # 1 pas d'annulation pour tout le déplacement
	_drag = true
	_dragMode = "move"
	_grabOffset = Vector2.ZERO
	var e = editor.selected_entity()
	if e == null:
		return
	var f := _screen_to_plane(pos, _entity_zr(e))
	var c := _entity_xy(e)
	_grabOffset = c - Vector2(f.x, f.y)

func _kx() -> float:
	return editor.kx()

func _entity_xy(e) -> Vector2:
	# positions PACK (nominal 360) → MONDE (×k) : gizmos/poignées alignés sur le rendu proportionnel
	match String(editor._selection["kind"]):
		"gate":
			var hi: int = editor.hole_sel()
			var holes: Array = e["holes"]
			if hi >= 0 and hi < holes.size():
				return Vector2(float(holes[hi]["x"]) * _kx(), float(holes[hi]["y"]))
			return Vector2(float(e["x"]) * _kx(), float(e["y"]))
		"magnet": return _magnet_xy(e)
		"finish": return Vector2.ZERO
		_: return Vector2(float(e["x"]) * _kx(), float(e["y"]))

func _on_drag(pos: Vector2) -> void:
	if _dragMode == "handle":
		var e = editor.selected_entity()
		if e == null:
			return
		var zr := _entity_zr(e)
		var f := _screen_to_plane(pos, zr)
		var kind := String(editor._selection["kind"])
		if _gizmoCorner == Vector2.ZERO:
			# poignée CENTRALE → déplacer
			editor.move_selected_world(f.x + _grabOffset.x, f.y + _grabOffset.y)
		else:
			# poignée de COIN → redimensionner (coin opposé fixe)
			var cx := (_gizmoOpp.x + f.x) * 0.5
			var cy := (_gizmoOpp.y + f.y) * 0.5
			var w := absf(f.x - _gizmoOpp.x)
			var h := absf(f.y - _gizmoOpp.y)
			if kind == "obstacle":
				editor.set_obstacle_size(w, h)
				editor.move_selected_world(cx, cy)
			elif kind == "gate":
				if editor.hole_sel() >= 0:
					editor.resize_gate_hole(cx, cy, w * 0.5, h * 0.5)
				else:
					editor.set_gate_size(w, h)
					editor.set_gate_position(cx, cy)
		return
	if _dragMode == "move":
		var e = editor.selected_entity()
		if e == null:
			return
		var zr := _entity_zr(e)
		var w := _screen_to_plane(pos, zr)
		editor.move_selected_world(w.x + _grabOffset.x, w.y + _grabOffset.y)
	elif _dragMode == "carve":
		var e = editor.selected_entity()
		if e == null:
			return
		var zr := _entity_zr(e)
		var w := _screen_to_plane(pos, zr)
		var cx := (_carveStart.x + w.x) * 0.5
		var cy := (_carveStart.y + w.y) * 0.5
		var hw := absf(w.x - _carveStart.x) * 0.5
		var hh := absf(w.y - _carveStart.y) * 0.5
		editor.resize_gate_hole(cx, cy, maxf(hw, 45.0), maxf(hh, 45.0))

func _begin_carve(pos: Vector2) -> void:
	editor.push_undo()
	var e = editor.selected_entity()
	_drag = true
	_dragMode = "carve"
	var zr := BUILD_AHEAD if e == null else _entity_zr(e)
	var w := _screen_to_plane(pos, zr)
	_carveStart = Vector2(w.x, w.y)

# ------------------------------------------------------------------- projection écran <-> monde
## Point monde (x,y,z_abs) sur le plan de construction (BUILD_AHEAD devant le joueur).
func _screen_to_build(screen: Vector2) -> Vector3:
	return _screen_to_plane(screen, BUILD_AHEAD)

## Point monde sur un plan à profondeur zr (z relatif au joueur). z renvoyé = z ABSOLU.
func _screen_to_plane(screen: Vector2, zr: float) -> Vector3:
	var cam: Camera3D = host.cam
	var dist: float = cam.position.z + zr * S   # distance caméra→plan (caméra en +Z regarde -Z)
	var p := cam.project_position(screen, dist)
	var gx := p.x / S
	var gy := -p.y / S
	return Vector3(gx, gy, host.game.playerZ + zr)

func _entity_zr(e) -> float:
	# z de l'entité = z LOCAL au niveau + base du niveau ; zr = abs - playerZ
	var base: float = host.game.editor_level_base(editor.level_index())
	return (base + float(e["z"])) - host.game.playerZ

# scène locale (identique à main3d._p3)
func _pl(x: float, y: float, zr: float) -> Vector3:
	return Vector3(x * S, -y * S, -zr * S)

# ------------------------------------------------------------------- hit-test (sélection)
## Petits objets (obstacle/loot/aimant) par distance à l'écran. Les MURS sont gérés à part (_hit_test_gate).
func _hit_test_small(screen: Vector2) -> Dictionary:
	var best := {"kind": "", "id": "", "level": 0, "d": PICK_PX, "zr": 1e9}
	var pack = editor.pack
	var pz: float = host.game.playerZ
	for li in range(pack["levels"].size()):
		var base: float = host.game.editor_level_base(li)
		var lvl = pack["levels"][li]
		for o in lvl["obstacles"]:
			_consider(best, screen, "obstacle", o, li, (base + float(o["z"])) - pz, float(o["x"]) * _kx(), float(o["y"]), float(o["w"]) * 0.5, float(o["h"]) * 0.5)
		for p in lvl["powerups"]:
			_consider(best, screen, "loot", p, li, (base + float(p["z"])) - pz, float(p["x"]) * _kx(), float(p["y"]), 42.0, 42.0)
		for m in lvl["magnets"]:
			var mp := _magnet_xy(m)
			var mr: float = 110.0 * float(m.get("size", 1.0))
			_consider(best, screen, "magnet", m, li, (base + float(m["z"])) - pz, mp.x, mp.y, mr, mr)
		for f in lvl.get("finishes", []):
			_consider(best, screen, "finish", f, li, (base + float(f["z"])) - pz, 0.0, 0.0, float(C.HALF_W) * 0.85, float(C.HALF_H) * 0.85)
	return best

## Le mur (gate) VISÉ = le PREMIER mur devant le joueur (celui qu'on VOIT en face quand on tape).
## L'ancienne règle « le plus proche du plan de construction » perçait parfois un mur INVISIBLE
## juste derrière (murs rapprochés) → trous fantômes sur le mauvais mur, mur visé resté PLEIN
## (bug David « je place des ouvertures mais ça ne traverse plus » : 8 trous partis sur le voisin).
func _hit_test_gate(_screen: Vector2) -> Dictionary:
	var best := {"kind": "", "id": "", "level": 0}
	var bestz := 1e18
	var pz: float = host.game.playerZ
	var pack = editor.pack
	for li in range(pack["levels"].size()):
		var base: float = host.game.editor_level_base(li)
		for g in pack["levels"][li]["gates"]:
			var gz: float = base + float(g["z"])
			if gz <= pz + 60.0 or gz - pz > DRAWZ:
				continue   # derrière (ou trop collé) / hors horizon
			if gz < bestz:
				bestz = gz
				best = {"kind": "gate", "id": String(g["id"]), "level": li, "z": gz}
	return best

func _consider(best: Dictionary, screen: Vector2, kind: String, e, li: int, zr: float, wx: float, wy: float, hw := 0.0, hh := 0.0) -> void:
	if zr < -200.0 or zr > DRAWZ:
		return
	var sp: Vector2 = host.cam.unproject_position(_pl(wx, wy, zr))
	var d := sp.distance_to(screen)
	# SÉLECTION PAR LA SURFACE (fix « je peux plus sélectionner mon cube ») : taper N'IMPORTE OÙ sur
	# l'objet suffit — on soustrait son rayon PROJETÉ à la distance au centre (gros cube = gros rayon).
	if hw > 0.0:
		var rim: Vector2 = host.cam.unproject_position(_pl(wx + hw, wy + hh, zr))
		d = maxf(0.0, d - rim.distance_to(sp))
	if d < float(best["d"]) or (d < PICK_PX and zr < float(best["zr"]) - 1.0 and d < float(best["d"]) + 18.0):
		best["kind"] = kind; best["id"] = String(e["id"]); best["level"] = li; best["d"] = d; best["zr"] = zr

func _magnet_xy(m) -> Vector2:
	if m.has("x"):   # aimant LIBRE (position 3 axes) : gizmo à sa vraie position (nominal → monde)
		return Vector2(float(m["x"]) * _kx(), float(m["y"]))
	match int(m["side"]):
		0: return Vector2(-float(C.HALF_W), 0.0)
		1: return Vector2(float(C.HALF_W), 0.0)
		2: return Vector2(0.0, -float(C.HALF_H))
		_: return Vector2(0.0, float(C.HALF_H))

# ------------------------------------------------------------------- gizmos 3D
func _rebuild_gizmos() -> void:
	_lv.clear(); _lc.clear(); _fv.clear(); _fc.clear()
	var t: String = editor.tool()
	if t != "select" and t != "hole":   # plan de construction visible seulement quand on POSE un objet
		_draw_build_plane()
	if t == "hole":
		_draw_hole_target()             # outil Ouverture : surligne le mur qui recevra le trou
	_draw_selection()
	_draw_lint()                        # murs INFRANCHISSABLES (lint) : cadre rouge pulsé
	_draw_marquee()                     # rectangle de multi-sélection en cours
	_draw_ghost()                       # FANTÔME : trajectoire de la balle du dernier test
	_commit()

## FANTÔME du dernier run de test : polyligne discrète de la trajectoire de la balle → on VOIT où elle
## est passée (et où elle a galéré) sans relancer. Coupée aux grands sauts (perte de balle/reset).
func _draw_ghost() -> void:
	var gpts: Array = editor.ghost
	if gpts.size() < 2:
		return
	var pZ: float = host.game.playerZ
	var gc := Color(0.45, 0.85, 0.95, 0.16)   # DISCRET (retour David : « ces traits c pas joli »)
	for i in range(gpts.size() - 1):
		var a: Vector3 = gpts[i]
		var b: Vector3 = gpts[i + 1]
		if absf(b.z - a.z) > 500.0:
			continue   # discontinuité (reset/perte) → on ne relie pas
		var za := a.z - pZ
		var zb := b.z - pZ
		if (za < -50.0 and zb < -50.0) or (za > DRAWZ and zb > DRAWZ):
			continue
		_seg(_pl(a.x, a.y, za), _pl(b.x, b.y, zb), gc)
	# CROIX ROUGES : là où la balle a été PERDUE pendant le test → on voit le passage coupable sans rejouer
	var lc := Color(1.0, 0.25, 0.2, 0.85)
	for gl in editor.ghost_losses:
		var lzr: float = (gl as Vector3).z - pZ
		if lzr < -50.0 or lzr > DRAWZ:
			continue
		var gx: float = (gl as Vector3).x
		var gy: float = (gl as Vector3).y
		_seg(_pl(gx - 26.0, gy - 26.0, lzr), _pl(gx + 26.0, gy + 26.0, lzr), lc)
		_seg(_pl(gx - 26.0, gy + 26.0, lzr), _pl(gx + 26.0, gy - 26.0, lzr), lc)

## Rectangle de sélection en cours (projeté sur le plan de construction) + surlignage du GROUPE.
func _draw_marquee() -> void:
	if _marquee:
		var a := _screen_to_plane(_marqueeStart, BUILD_AHEAD)
		var b := _screen_to_plane(_marqueeEnd, BUILD_AHEAD)
		var x0 := minf(a.x, b.x); var x1 := maxf(a.x, b.x)
		var y0 := minf(a.y, b.y); var y1 := maxf(a.y, b.y)
		_rect(x0, y0, x1, y1, BUILD_AHEAD, Color(0.3, 1.0, 1.0, 0.9))
		_quad(_pl(x0, y0, BUILD_AHEAD), _pl(x1, y0, BUILD_AHEAD), _pl(x1, y1, BUILD_AHEAD), _pl(x0, y1, BUILD_AHEAD), Color(0.3, 1.0, 1.0, 0.08))
	# GROUPE sélectionné : cadre cyan sur chaque élément
	if editor.multi_active():
		var li: int = editor.level_index()
		var base: float = host.game.editor_level_base(li)
		var lvl = editor.pack["levels"][li]
		var pul := 0.5 + 0.4 * sin(_pulse * 5.0)
		for s in editor.multi_selection():
			var arrk: String = {"gate": "gates", "obstacle": "obstacles", "loot": "powerups", "magnet": "magnets"}.get(String(s["kind"]), "")
			if arrk == "":
				continue
			for e in lvl[arrk]:
				if String(e["id"]) != String(s["id"]):
					continue
				var zr: float = (base + float(e["z"])) - float(host.game.playerZ)
				if zr < -100.0 or zr > DRAWZ:
					break
				if String(s["kind"]) == "obstacle":
					var w2 := float(e["w"]) * 0.5; var h2 := float(e["h"]) * 0.5
					_rect(float(e["x"]) * _kx() - w2, float(e["y"]) - h2, float(e["x"]) * _kx() + w2, float(e["y"]) + h2, zr, Color(0.2, 1.0, 1.0, pul))
				else:
					var xy: Vector2 = _magnet_xy(e) if String(s["kind"]) == "magnet" else Vector2(float(e["x"]) * _kx(), float(e["y"]))
					_marker(xy.x, xy.y, zr, Color(0.2, 1.0, 1.0, pul))
				break

## LINT : chaque mur qu'aucune balle ne peut franchir est marqué d'un CADRE ROUGE pulsé + croix.
func _draw_lint() -> void:
	if editor._lintBad.is_empty():
		return
	var hw := float(C.HALF_W)
	var hh := float(C.HALF_H)
	var pul := 0.45 + 0.4 * sin(_pulse * 4.0)
	for id in editor._lintBad:
		var zr: float = float(editor._lintBad[id]) - float(host.game.playerZ)
		if zr < -100.0 or zr > DRAWZ:
			continue
		var rc := Color(1.0, 0.16, 0.12, pul)
		_rect(-hw, -hh, hw, hh, zr, rc)
		_rect(-hw * 0.97, -hh * 0.97, hw * 0.97, hh * 0.97, zr, Color(1.0, 0.3, 0.2, pul * 0.6))
		_seg(_pl(-hw * 0.5, -hh * 0.5, zr), _pl(hw * 0.5, hh * 0.5, zr), rc)   # croix = « bloqué »
		_seg(_pl(hw * 0.5, -hh * 0.5, zr), _pl(-hw * 0.5, hh * 0.5, zr), rc)

## Surligne le mur le plus proche (cible de l'outil Ouverture) + ses trous existants.
func _draw_hole_target() -> void:
	var gw := _hit_test_gate(Vector2.ZERO)
	if gw["kind"] != "gate":
		return
	var g := _pack_gate(int(gw["level"]), String(gw["id"]))
	if g.is_empty():
		return
	var zr: float = (host.game.editor_level_base(int(gw["level"])) + float(g["z"])) - float(host.game.playerZ)
	if zr < -200.0 or zr > DRAWZ:
		return
	var hw := float(C.HALF_W)
	var hh := float(C.HALF_H)
	var glow := 0.4 + 0.35 * sin(_pulse * 5.0)
	_rect(-hw, -hh, hw, hh, zr, Color(0.3, 1.0, 0.7, glow))   # mur ciblé
	for h in g["holes"]:
		var x := float(h["x"]) * _kx(); var y := float(h["y"])
		var w2 := float(h["w"]) * 0.5; var h2 := float(h["h"]) * 0.5
		_rect(x - w2, y - h2, x + w2, y + h2, zr, Color(0.3, 1.0, 0.7, 0.4))
	_draw_passage(int(gw["level"]), float(g["z"]), zr)   # APERÇU vert = où la balle passe

func _draw_build_plane() -> void:
	var hw := float(C.HALF_W)
	var hh := float(C.HALF_H)
	var zr := BUILD_AHEAD
	var acc := _tool_color()
	# voile léger sur la section
	_quad(_pl(-hw, -hh, zr), _pl(hw, -hh, zr), _pl(hw, hh, zr), _pl(-hw, hh, zr), Color(acc.r, acc.g, acc.b, 0.05))
	# GRILLE : lignes des cases (placement Minecraft aligné)
	var cw := _cell_w()
	var ch := _cell_h()
	var gl := Color(acc.r, acc.g, acc.b, 0.22)
	for c in range(1, GCOLS):
		var x := -hw + float(c) * cw
		_seg(_pl(x, -hh, zr), _pl(x, hh, zr), gl)
	for r in range(1, GROWS):
		var y := -hh + float(r) * ch
		_seg(_pl(-hw, y, zr), _pl(hw, y, zr), gl)
	# cadre net
	_rect(-hw, -hh, hw, hh, zr, Color(acc.r, acc.g, acc.b, 0.5))

func _draw_selection() -> void:
	var e = editor.selected_entity()
	if e == null:
		return
	var zr := _entity_zr(e)
	if zr < -200.0 or zr > DRAWZ:
		return
	var glow := 0.55 + 0.45 * sin(_pulse * 6.0)
	var sel := Color(0.1, 1.0, 1.0, 0.9)
	var kind := String(editor._selection["kind"])
	match kind:
		"gate":
			var hw := float(C.HALF_W)
			var hh := float(C.HALF_H)
			_rect(-hw, -hh, hw, hh, zr, Color(1.0, 1.0, 1.0, 0.25))   # contour du mur
			var bx := float(e.get("x", 0.0))
			var by := float(e.get("y", 0.0))
			var bw := float(e.get("w", hw * 2.0)) * 0.5
			var bh := float(e.get("h", hh * 2.0)) * 0.5
			var bcol := Color(1.0, 0.82, 0.22, 0.82) if editor.hole_sel() < 0 else Color(1.0, 0.82, 0.22, 0.34)
			_rect(bx - bw, by - bh, bx + bw, by + bh, zr, bcol)
			_quad(_pl(bx - bw, by - bh, zr), _pl(bx + bw, by - bh, zr), _pl(bx + bw, by + bh, zr), _pl(bx - bw, by + bh, zr), Color(bcol.r, bcol.g, bcol.b, 0.08))
			var holes: Array = e["holes"]
			var hsel: int = editor.hole_sel()
			for i in range(holes.size()):
				var h = holes[i]
				var hx := float(h["x"]) * _kx(); var hy := float(h["y"])
				var hhw := float(h["w"]) * 0.5; var hhh := float(h["h"]) * 0.5
				var col := Color(0.2, 1.0, 0.7, glow) if i == hsel else Color(0.25, 0.85, 1.0, 0.7)
				_rect(hx - hhw, hy - hhh, hx + hhw, hy + hhh, zr, col)   # chaque ouverture
			_draw_passage(editor.level_index(), float(e["z"]), zr)   # APERÇU vert = où la balle passe
		"obstacle":
			var w := float(e["w"]) * 0.5; var h := float(e["h"]) * 0.5
			var x := float(e["x"]) * _kx(); var y := float(e["y"])
			_rect(x - w, y - h, x + w, y + h, zr, sel)
			_quad(_pl(x - w, y - h, zr), _pl(x + w, y - h, zr), _pl(x + w, y + h, zr), _pl(x - w, y + h, zr), Color(sel.r, sel.g, sel.b, 0.12 * glow))
		"loot":
			_marker(float(e["x"]) * _kx(), float(e["y"]), zr, Color(0.5, 1.0, 0.6, glow))
		"magnet":
			var mp := _magnet_xy(e)
			_marker(mp.x, mp.y, zr, Color(0.7, 0.6, 1.0, glow))
	_draw_handles()   # poignées de redimension (coins) + déplacement (centre)

## Rectangle éditable de la sélection courante (pour les poignées) : obstacle = w/h/x/y ; mur = ouverture
## sous-sélectionnée. Renvoie {ok, cx, cy, hw, hh, zr} en coords monde, ou {ok:false}.
func _sel_rect() -> Dictionary:
	var e = editor.selected_entity()
	if e == null:
		return {"ok": false}
	var zr := _entity_zr(e)
	match String(editor._selection["kind"]):
		"obstacle":
			return {"ok": true, "cx": float(e["x"]) * _kx(), "cy": float(e["y"]), "hw": float(e["w"]) * 0.5, "hh": float(e["h"]) * 0.5, "zr": zr}
		"gate":
			# Poignées 1-doigt UNIQUEMENT sur l'OUVERTURE sous-sélectionnée. Un mur SANS ouverture n'a PAS
			# de poignées (sinon la poignée centrale du pavé plein couvrait tout l'écran → impossible de
			# sélectionner un autre mur). Le pavé du mur se dimensionne via l'inspecteur (Largeur/Hauteur) ou au pinch.
			var hi: int = editor.hole_sel()
			var holes: Array = e["holes"]
			if hi >= 0 and hi < holes.size():
				var h = holes[hi]
				return {"ok": true, "cx": float(h["x"]) * _kx(), "cy": float(h["y"]), "hw": float(h["w"]) * 0.5, "hh": float(h["h"]) * 0.5, "zr": zr}
			return {"ok": false}
	return {"ok": false}

## Poignée = petit carré plein (unités monde) à (x,y,zr).
func _handle(x: float, y: float, zr: float, col: Color) -> void:
	_quad(_pl(x - HANDLE_HS, y - HANDLE_HS, zr), _pl(x + HANDLE_HS, y - HANDLE_HS, zr), _pl(x + HANDLE_HS, y + HANDLE_HS, zr), _pl(x - HANDLE_HS, y + HANDLE_HS, zr), col)
	_rect(x - HANDLE_HS, y - HANDLE_HS, x + HANDLE_HS, y + HANDLE_HS, zr, Color(1, 1, 1, 0.9))

## Dessine les 4 poignées de coin (redimension) + la poignée centrale (déplacement) de la sélection.
func _draw_handles() -> void:
	if editor.tool() != "select" or editor.multi_active():   # groupe = pas de poignées individuelles
		return
	var r := _sel_rect()
	if not r.get("ok", false):
		return
	var cx: float = r["cx"]; var cy: float = r["cy"]; var hw: float = r["hw"]; var hh: float = r["hh"]; var zr: float = r["zr"]
	var cc := Color(1.0, 0.85, 0.2, 0.9)   # coins = jaune (redimension)
	for sx in [-1.0, 1.0]:
		for sy in [-1.0, 1.0]:
			_handle(cx + sx * hw, cy + sy * hh, zr, cc)
	_handle(cx, cy, zr, Color(0.2, 1.0, 1.0, 0.9))   # centre = cyan (déplacer)

func _tool_color() -> Color:
	match editor.tool():
		"gate": return Color(0.5, 0.85, 1.0)
		"cube": return Color(1.0, 0.6, 0.3)
		"obstacle": return Color(1.0, 0.6, 0.3)
		"loot": return Color(0.5, 1.0, 0.6)
		"magnet": return Color(0.75, 0.6, 1.0)
	return Color(0.5, 0.85, 1.0)

func _marker(x: float, y: float, zr: float, col: Color) -> void:
	var s := 70.0
	_seg(_pl(x - s, y, zr), _pl(x, y - s, zr), col)
	_seg(_pl(x, y - s, zr), _pl(x + s, y, zr), col)
	_seg(_pl(x + s, y, zr), _pl(x, y + s, zr), col)
	_seg(_pl(x, y + s, zr), _pl(x - s, y, zr), col)

## APERÇU DU PASSAGE : surligne en VERT là où la BALLE (rayon inclus) peut réellement passer à travers ce mur.
## Source de vérité = Level.gate_openings sur le mur CŒUR (même calcul que la collision) → tient compte de la
## forme (demi/quart), du pavé de taille libre ET des multi-ouvertures. Trop étroit pour la balle = pas de vert.
func _draw_passage(li: int, gz_local: float, zr: float) -> void:
	var zabs: float = host.game.editor_level_base(li) + gz_local
	var core := {}
	for cg in host.game.gates:
		if absf(float(cg["z"]) - zabs) < 1.0:
			core = cg
			break
	if core.is_empty():
		return
	var dims := {"HALF_W": float(C.HALF_W), "HALF_H": float(C.HALF_H)}
	var br := float(C.BALL_R)
	for op in Level.gate_openings(core, 0.0, dims):   # t=0 = aperçu statique (phase 0 des ouvertures animées)
		var iw: float = float(op["hw"]) - br
		var ih: float = float(op["hh"]) - br
		if iw <= 2.0 or ih <= 2.0:
			continue   # la balle ne rentre pas → rien (signale "trop serré")
		var ox: float = float(op["x"]); var oy: float = float(op["y"])
		var osh := String(op.get("shape", "rect"))
		if osh != "rect" or float(op.get("rot", 0.0)) != 0.0:
			# FORME : polygone rétréci de BALL_R (aperçu du passage réel), rempli en éventail
			var op2 := {"x": ox, "y": oy, "hw": iw, "hh": ih, "shape": osh, "rot": float(op.get("rot", 0.0))}
			var pts: Array = Level.opening_polygon(op2, 16)
			var pc: Vector2 = Level.opening_pass_center(op2)
			for i in range(pts.size()):
				var pa: Vector2 = pts[i]
				var pb: Vector2 = pts[(i + 1) % pts.size()]
				_quad(_pl(pc.x, pc.y, zr), _pl(pa.x, pa.y, zr), _pl(pb.x, pb.y, zr), _pl(pc.x, pc.y, zr), Color(0.25, 1.0, 0.5, 0.22))
			continue
		_quad(_pl(ox - iw, oy - ih, zr), _pl(ox + iw, oy - ih, zr), _pl(ox + iw, oy + ih, zr), _pl(ox - iw, oy + ih, zr), Color(0.25, 1.0, 0.5, 0.22))

func _rect(x0: float, y0: float, x1: float, y1: float, zr: float, col: Color) -> void:
	var a := _pl(x0, y0, zr); var b := _pl(x1, y0, zr); var c := _pl(x1, y1, zr); var d := _pl(x0, y1, zr)
	_seg(a, b, col); _seg(b, c, col); _seg(c, d, col); _seg(d, a, col)

func _seg(a: Vector3, b: Vector3, col: Color) -> void:
	_lv.append(a); _lc.append(col); _lv.append(b); _lc.append(col)

func _quad(a: Vector3, b: Vector3, c: Vector3, d: Vector3, col: Color) -> void:
	_fv.append(a); _fc.append(col); _fv.append(b); _fc.append(col); _fv.append(c); _fc.append(col)
	_fv.append(a); _fc.append(col); _fv.append(c); _fc.append(col); _fv.append(d); _fc.append(col)

func _commit() -> void:
	var iml := ImmediateMesh.new()
	if _lv.size() > 0:
		iml.surface_begin(Mesh.PRIMITIVE_LINES)
		for i in range(_lv.size()):
			iml.surface_set_color(_lc[i]); iml.surface_add_vertex(_lv[i])
		iml.surface_end()
	_gizmoLines.mesh = iml
	var imf := ImmediateMesh.new()
	if _fv.size() > 0:
		imf.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
		for i in range(_fv.size()):
			imf.surface_set_color(_fc[i]); imf.surface_add_vertex(_fv[i])
		imf.surface_end()
	_gizmoFills.mesh = imf
