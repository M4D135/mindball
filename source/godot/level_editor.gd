## LevelEditorOverlay — CERVEAU + HUD tactile de l'éditeur LIVE.
## L'édition se fait DANS la vue 3D du jeu (cf. editor3d.gd) : on avance/recule dans le couloir et
## on place murs/obstacles/loots/aimants directement là où on est. Ce script détient le PACK et l'état
## (outil courant, niveau courant, sélection), le HUD fin (barre d'outils + nav maintien + inspecteur)
## et le menu secondaire (liste niveaux / thème / JSON / save). Il NE dessine PLUS de carte 2D abstraite.
## La couche 3D (editor3d.gd) lit cet état et appelle place_at / move_selected_world / resize_gate_hole.
class_name LevelEditorOverlay
extends Control

signal pack_changed(pack)
signal quit_requested

const C := preload("res://core/constants.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const Level := preload("res://core/level.gd")

const SAVE_PATH := "user://ricochey_levels.json"

var game
var pack: Dictionary = EditorLevel.default_pack()
var save_path := SAVE_PATH
var slot_title := "Ricochey player levels"
var slot_min_levels := 1
var active := false

# --- état d'édition partagé avec editor3d.gd ---
var _level := 0
var _tool := "select"   # défaut = Sélection : taper NE crée rien (sélectionne/déplace). Les outils créent.
var _holeSel := -1      # ouverture sous-sélectionnée dans le mur courant (-1 = aucune)
var _selection := {"kind": "", "id": ""}
var _clip := {}         # presse-papier (copier/coller un élément)
var _seq := 0           # compteur pour des ids uniques (dupliquer/coller)
# --- PIPETTE : le prochain tap dans la vue 3D échantillonne la couleur d'un élément → sélection courante ---
var _pipetteKey := ""   # clé couleur armée ("" = pipette inactive)
# --- TEST CONTEXTUEL : play depuis l'éditeur avec RETOUR AUTO + restauration complète du contexte ---
var _testCtx := {}       # {z, tool, sel, hole, level, from_here} sauvé au lancement ({} = pas de test)
var test_mode := false   # true pendant un run de test (main3d surveille la fin et rappelle resume_from_test)
var test_loses := 0      # pertes de balle pendant le test (verdict)
var _playDownMs := 0     # appui long sur ▶ = « play d'ici »
# --- LINT de passabilité : murs qu'AUCUNE balle ne peut franchir (aucune ouverture ≥ BALL_R) ---
var _lintBad := {}       # id de mur → z ABSOLU (pour le rendu rouge dans la vue)
# --- MULTI-SÉLECTION (marquee) : [{kind,id}] ; _selection reste l'élément PRINCIPAL (compat inspecteur) ---
var _multiSel: Array = []
# --- PEINTURE (drag-to-paint, outil Cube) : toute la session de glissé = UN SEUL cran d'undo ---
var _painting := false
# --- OUTLINER : filtre par type ("" = tous) ---
var _entityFilter := ""
# --- PREVIEW A/B (nuancier) : maintien = essai temporaire ; relâcher SUR la case = commit ; glisser hors = annule ---
var _abDict := {}        # entité en preview ({} = aucun)
var _abKey := ""
var _abOld := ""
var _abCommitted := false
# --- FANTÔME du dernier run de test : trace de la balle, affichée dans l'éditeur (session, pas le pack) ---
var ghost: Array = []    # [{x,y,z absolus}] rempli par main3d pendant le test
var ghost_losses: Array = []   # positions où la balle a été PERDUE pendant le test (croix rouges)
# --- PANNEAU-PILULE : inspecteur replié en pastille (juger la scène plein écran) ---
var _inspectorCollapsed := true   # panneau propriétés FERMÉ par défaut (bouton-pilule pour l'ouvrir)
var _pillBtn: Button
# --- AUTOSAVE : plus JAMAIS de travail perdu (kill de l'app, redéploiement, crash) ---
var _dirty := false          # une mutation a eu lieu depuis la dernière écriture disque
var _lastSaveMs := 0
# --- CONFIRMATION du bouton « Vider » (action destructrice → 2 taps) ---
var _clearArmedMs := 0
var _clearBtn: Button
## NUANCIER tactile : 24 couleurs choisies (vives / sombres / neutres) — gros carrés, zéro popup.
const PALETTE: Array = [
	"ff1a8c", "ff5f46", "ffb914", "96ff28", "32ff96", "00e1ff", "1e96ff", "3c37eb", "a02dff", "ff1e50", "ff78eb", "ffffff",
	"8c0f4d", "8c3423", "8c660b", "4d8c14", "1a8c50", "00788c", "104d8c", "1e1a78", "55198c", "8c1029", "b4b4c8", "1e1e28",
]
var scrub_dir := 0        # -1 recule · 0 · +1 avance (piloté par les boutons maintien, lu par editor3d)
var scrub_key := 0        # scrub clavier desktop (recalculé chaque frame par main3d, séparé des boutons)
var scrub_fast := false   # multiplicateur de vitesse de scrub (boost)
var z_nudge_dir := 0      # déplacement EN PROFONDEUR de l'objet sélectionné (-1 recule · +1 avance)

# --- HISTORIQUE (annuler / refaire) : snapshots du pack ---
var _undo: Array = []
var _redo: Array = []
var _lastUndoMs := 0
const UNDO_CAP := 60

## À appeler AVANT une mutation discrète (pose, suppression, ajout, début de drag).
func push_undo() -> void:
	ghost = []
	ghost_losses = []   # toute ÉDITION rend le fantôme du dernier run obsolète → on l'efface
	_undo.append(pack.duplicate(true))
	if _undo.size() > UNDO_CAP:
		_undo.pop_front()
	_redo.clear()
	# STATUT : toute édition repasse le niveau courant en « brouillon » (testé/validé n'est plus garanti).
	if not pack["levels"].is_empty():
		var _lv0 := _current_level()
		var _ost := String(_lv0.get("status", "brouillon"))
		if _ost != "brouillon" and _status != null:
			# GARDE-FOU : ne jamais dégrader une marque QA en silence (50 niveaux à suivre)
			_status.text = "ATTENTION: niveau %s repasse en BROUILLON (Annuler pour restaurer)" % ("VALIDE" if _ost == "valide" else "TESTE")
		_lv0["status"] = "brouillon"

## Version coalescée (600 ms) pour les réglages continus de l'inspecteur (SpinBox) → 1 pas d'undo par salve.
func push_undo_coalesced() -> void:
	var t := Time.get_ticks_msec()
	if t - _lastUndoMs < 600:
		_lastUndoMs = t
		return
	_lastUndoMs = t
	push_undo()

func can_undo() -> bool: return not _undo.is_empty()
func can_redo() -> bool: return not _redo.is_empty()

func undo() -> void:
	if _undo.is_empty():
		if _status != null: _status.text = "Rien à annuler"
		return
	_redo.append(pack.duplicate(true))
	pack = _undo.pop_back()
	_history_applied("Annulé")

func redo() -> void:
	if _redo.is_empty():
		if _status != null: _status.text = "Rien à refaire"
		return
	_undo.append(pack.duplicate(true))
	pack = _redo.pop_back()
	_history_applied("Refait")

func _history_applied(msg: String) -> void:
	_level = clampi(_level, 0, pack["levels"].size() - 1)
	_multiSel = []   # le groupe peut ne plus exister après undo/redo — la sélection simple, elle, survit
	# GARDE la sélection à travers undo/redo si l'élément existe encore (l'inspecteur ne disparaît plus à chaque annulation)
	if _selected_entity() == null:
		_selection = {"kind": "", "id": ""}
		_holeSel = -1
	elif String(_selection["kind"]) == "gate":
		var ge = _selected_entity()
		var nh: int = (ge["holes"] as Array).size() if ge != null and ge.has("holes") else 0
		_holeSel = clampi(_holeSel, -1, nh - 1)
	if game != null:
		game.set_editor_pack(pack)
		game.editor_rebuild()
	pack_changed.emit(pack)
	_refresh_all()
	if _status != null:
		_status.text = msg

var _refreshing := false
var _menuOpen := false

# --- widgets HUD live ---
var _topBar: PanelContainer
var _bottomBar: PanelContainer
var _undoBtn: Button
var _redoBtn: Button
var _level_pager: Label
var _inspectorPanel: PanelContainer
var _inspector: VBoxContainer
var _menuPanel: PanelContainer
var _tabs: TabContainer
var _toolButtons := {}
var _level_label: Label
var _status: Label
var _depth_label: Label

# --- widgets menu secondaire ---
var _theme_box: VBoxContainer
var _level_list: ItemList
var _level_name: LineEdit
var _pack_title: LineEdit
var _summary: Label
var _json: TextEdit
var _shareCode: LineEdit   # code de PARTAGE entre joueurs (envoyer/recevoir un pack via le serveur)
var _entity_list: ItemList        # OUTLINER : liste des éléments du niveau courant
var _entityRows: Array = []       # [{kind,id}] parallèle à _entity_list (index → sélection)

## Icônes DESSINÉES (vectoriel) — les emoji/glyphes ne s'affichent pas avec la police par défaut sur iOS.
## Fiable sur tout appareil. mouse_filter IGNORE → le tap passe au Button parent.
class IconView:
	extends Control
	var kind := ""
	var tint := Color(0.95, 0.97, 1.0)
	func _draw() -> void:
		var cx := size.x * 0.5
		var cy := size.y * 0.5
		var s := minf(size.x, size.y) * 0.5 - 3.0
		if s <= 1.0:
			return
		var col := tint
		var lw := maxf(2.0, s * 0.16)
		match kind:
			"finish":
				# DRAPEAU À DAMIER : mât + drapeau 3×2
				draw_line(Vector2(cx - s * 0.75, cy - s * 0.9), Vector2(cx - s * 0.75, cy + s * 0.9), col, lw)
				var fsz := s * 0.5
				for fi in range(3):
					for fj in range(2):
						var rr := Rect2(cx - s * 0.72 + fi * fsz, cy - s * 0.85 + fj * fsz, fsz, fsz)
						if (fi + fj) % 2 == 0:
							draw_rect(rr, col, true)
						else:
							draw_rect(rr, col, false, maxf(1.5, lw * 0.5))
			"erase":
				# GOMME : bloc incliné (moitié pleine) + trait de gommage dessous
				draw_set_transform(Vector2(cx, cy), -0.5, Vector2.ONE)
				draw_rect(Rect2(-s * 0.55, -s * 0.35, s * 1.1, s * 0.7), col, false, lw)
				draw_rect(Rect2(-s * 0.55, -s * 0.35, s * 0.45, s * 0.7), col, true)
				draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)
				draw_line(Vector2(cx - s * 0.5, cy + s * 0.75), Vector2(cx + s * 0.6, cy + s * 0.75), col, lw)
			"select":
				var p := PackedVector2Array([
					Vector2(cx - s * 0.45, cy - s * 0.75), Vector2(cx - s * 0.45, cy + s * 0.6),
					Vector2(cx - s * 0.08, cy + s * 0.22), Vector2(cx + s * 0.18, cy + s * 0.78),
					Vector2(cx + s * 0.4, cy + s * 0.68), Vector2(cx + s * 0.12, cy + s * 0.12),
					Vector2(cx + s * 0.5, cy + s * 0.08)])
				draw_colored_polygon(p, col)
			"cube":
				var t := Vector2(cx, cy - s * 0.9); var l := Vector2(cx - s * 0.82, cy - s * 0.4)
				var r := Vector2(cx + s * 0.82, cy - s * 0.4); var b := Vector2(cx, cy + s * 0.1)
				var bl := Vector2(cx - s * 0.82, cy + s * 0.5); var br := Vector2(cx + s * 0.82, cy + s * 0.5)
				var bb := Vector2(cx, cy + s * 0.95)
				draw_colored_polygon(PackedVector2Array([t, r, b, l]), col)
				draw_colored_polygon(PackedVector2Array([l, b, bb, bl]), Color(col.r * 0.55, col.g * 0.55, col.b * 0.62))
				draw_colored_polygon(PackedVector2Array([b, r, br, bb]), Color(col.r * 0.78, col.g * 0.78, col.b * 0.85))
			"gate":
				var rc := Rect2(cx - s * 0.85, cy - s * 0.7, s * 1.7, s * 1.4)
				draw_rect(rc, col, false, lw)
				draw_line(Vector2(rc.position.x, cy), Vector2(rc.end.x, cy), col, lw * 0.7)
				draw_line(Vector2(cx, rc.position.y), Vector2(cx, cy), col, lw * 0.7)
				draw_line(Vector2(cx - s * 0.42, cy), Vector2(cx - s * 0.42, rc.end.y), col, lw * 0.7)
				draw_line(Vector2(cx + s * 0.42, cy), Vector2(cx + s * 0.42, rc.end.y), col, lw * 0.7)
			"hole":
				var rw := Rect2(cx - s * 0.85, cy - s * 0.82, s * 1.7, s * 1.64)
				draw_rect(rw, col, false, lw)
				draw_rect(Rect2(cx - s * 0.34, cy - s * 0.42, s * 0.68, s * 0.84), Color(0.05, 0.06, 0.09, 0.98), true)
			"loot":
				draw_colored_polygon(PackedVector2Array([Vector2(cx, cy - s * 0.92), Vector2(cx + s * 0.7, cy), Vector2(cx, cy + s * 0.92), Vector2(cx - s * 0.7, cy)]), col)
			"magnet":
				draw_arc(Vector2(cx, cy - s * 0.1), s * 0.62, PI, TAU, 22, col, lw)
				draw_line(Vector2(cx - s * 0.62, cy - s * 0.1), Vector2(cx - s * 0.62, cy + s * 0.7), col, lw)
				draw_line(Vector2(cx + s * 0.62, cy - s * 0.1), Vector2(cx + s * 0.62, cy + s * 0.7), col, lw)
			"menu":
				for i in range(3):
					var y := cy + (float(i) - 1.0) * s * 0.5
					draw_line(Vector2(cx - s * 0.7, y), Vector2(cx + s * 0.7, y), col, lw)
			"play":
				draw_colored_polygon(PackedVector2Array([Vector2(cx - s * 0.5, cy - s * 0.7), Vector2(cx + s * 0.7, cy), Vector2(cx - s * 0.5, cy + s * 0.7)]), col)
			"save":
				draw_line(Vector2(cx, cy - s * 0.75), Vector2(cx, cy + s * 0.35), col, lw)
				draw_line(Vector2(cx - s * 0.4, cy - s * 0.05), Vector2(cx, cy + s * 0.4), col, lw)
				draw_line(Vector2(cx + s * 0.4, cy - s * 0.05), Vector2(cx, cy + s * 0.4), col, lw)
				draw_line(Vector2(cx - s * 0.7, cy + s * 0.7), Vector2(cx + s * 0.7, cy + s * 0.7), col, lw)
			"close":
				draw_line(Vector2(cx - s * 0.6, cy - s * 0.6), Vector2(cx + s * 0.6, cy + s * 0.6), col, lw)
				draw_line(Vector2(cx + s * 0.6, cy - s * 0.6), Vector2(cx - s * 0.6, cy + s * 0.6), col, lw)
			"chev_l":
				draw_line(Vector2(cx + s * 0.35, cy - s * 0.7), Vector2(cx - s * 0.35, cy), col, lw)
				draw_line(Vector2(cx - s * 0.35, cy), Vector2(cx + s * 0.35, cy + s * 0.7), col, lw)
			"chev_r":
				draw_line(Vector2(cx - s * 0.35, cy - s * 0.7), Vector2(cx + s * 0.35, cy), col, lw)
				draw_line(Vector2(cx + s * 0.35, cy), Vector2(cx - s * 0.35, cy + s * 0.7), col, lw)
			"plus":
				draw_line(Vector2(cx - s * 0.7, cy), Vector2(cx + s * 0.7, cy), col, lw)
				draw_line(Vector2(cx, cy - s * 0.7), Vector2(cx, cy + s * 0.7), col, lw)
			"undo":
				var c := Vector2(cx, cy + s * 0.08)
				var rr := s * 0.56
				draw_arc(c, rr, deg_to_rad(15.0), deg_to_rad(300.0), 26, col, lw)
				var tp := c + Vector2(cos(deg_to_rad(15.0)), sin(deg_to_rad(15.0))) * rr
				draw_line(tp, tp + Vector2(-s * 0.36, -s * 0.06), col, lw)
				draw_line(tp, tp + Vector2(-s * 0.02, s * 0.40), col, lw)
			"redo":
				var c := Vector2(cx, cy + s * 0.08)
				var rr := s * 0.56
				draw_arc(c, rr, deg_to_rad(165.0), deg_to_rad(-120.0), 26, col, lw)
				var tp := c + Vector2(cos(deg_to_rad(165.0)), sin(deg_to_rad(165.0))) * rr
				draw_line(tp, tp + Vector2(s * 0.36, -s * 0.06), col, lw)
				draw_line(tp, tp + Vector2(s * 0.02, s * 0.40), col, lw)

var _s := 1.0   # facteur d'échelle UI selon la résolution (iPad hi-DPI = boutons/polices plus gros)

func _ready() -> void:
	set_anchors_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE   # la vue 3D reste tappable ; seuls les strips STOP mangent l'input
	# ÉCHELLE : sur iPad/iPhone en résolution native, tout doit grandir proportionnellement à l'écran.
	var vpy := get_viewport_rect().size.y
	if vpy < 10.0:
		vpy = 1200.0
	_s = clampf(vpy / 1000.0, 0.95, 2.7)
	var th := Theme.new()
	th.default_font_size = int(16.0 * _s)   # scale GLOBAL de tout le texte de l'éditeur
	theme = th
	_sync_to_viewport()
	if get_viewport() != null:
		get_viewport().size_changed.connect(_sync_to_viewport)
	_build_ui()
	_load_pack()
	_refresh_all()
	_set_visible(false)

func _sync_to_viewport() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)

# ------------------------------------------------------------------- API publique
func setup(g) -> void:
	game = g
	if game != null:
		game.set_editor_pack(pack)
		game.editor_rebuild()
		pack_changed.emit(pack)

func set_slot(path: String, title: String, min_levels := 1) -> Dictionary:
	if path == save_path and slot_min_levels == maxi(1, int(min_levels)):
		return pack
	if _dirty:
		_write_save()
	save_path = path
	slot_title = title
	slot_min_levels = maxi(1, int(min_levels))
	_load_pack()
	_level = clampi(_level, 0, pack["levels"].size() - 1)
	_selection = {"kind": "", "id": ""}
	_holeSel = -1
	_multiSel = []
	_undo.clear()
	_redo.clear()
	ghost = []
	ghost_losses = []
	if game != null:
		game.set_editor_pack(pack)
		game.editor_rebuild()
	pack_changed.emit(pack)
	_refresh_all()
	return pack

func get_pack() -> Dictionary:
	return pack

func toggle() -> void:
	# Ouverture NORMALE (pas un retour de test) : le fantôme du vieux run est du BRUIT → effacé.
	# Il ne s'affiche que juste après un test (resume_from_test), jusqu'à la première édition.
	if not active and not test_mode:
		ghost = []
		ghost_losses = []
	_set_active(not active)

func tool() -> String:
	return _tool

func current_level() -> Dictionary:
	return _current_level()

func level_index() -> int:
	return _level

## z absolu du plan de placement → (niveau, z local). Crée l'entité de l'outil courant, la sélectionne.
## SAUT au mur PRÉCÉDENT/SUIVANT du niveau courant : la vraie boucle de travail (régler les
## ouvertures mur par mur) sans scrub — se place pile au plan de construction devant le mur cible.
func _jump_gate(dir: int) -> void:
	if game == null:
		return
	var zs: Array = []
	for g in _current_level()["gates"]:
		zs.append(_level_base() + float(g["z"]))
	if zs.is_empty():
		if _status != null:
			_status.text = "Aucun mur dans ce niveau"
		return
	zs.sort()
	var cur: float = game.playerZ + 820.0   # plan de construction (editor3d.BUILD_AHEAD)
	var target := -1.0
	var k := 0
	if dir > 0:
		for i in range(zs.size()):
			if float(zs[i]) > cur + 30.0:
				target = float(zs[i]); k = i
				break
		if target < 0.0:
			target = float(zs[0]); k = 0   # boucle au premier mur
	else:
		for i in range(zs.size() - 1, -1, -1):
			if float(zs[i]) < cur - 30.0:
				target = float(zs[i]); k = i
				break
		if target < 0.0:
			target = float(zs[zs.size() - 1]); k = zs.size() - 1   # boucle au dernier
	game.playerZ = clampf(target - 820.0, 0.0, maxf(0.0, game.editor_span() - 100.0))
	if _status != null:
		_status.text = "Mur %d/%d" % [k + 1, zs.size()]

# OUTILS À MÉMOIRE : les réglages de la dernière entité ÉDITÉE par type sont réappliqués à la POSE
# suivante (régler une fois, tamponner en série — 50 niveaux). Position/id restent ceux du tap.
var _lastDefaults := {}
const _MEMO_KEYS := {
	"cube": ["w", "h", "d", "color", "cassable", "hp", "shape", "kind", "drop", "angle", "rx", "ry", "mode", "amp", "speed"],
	"loot": ["kind"],
	"gate": ["thick", "color"],
	"magnet": ["size", "thick", "strength", "zr"],
}

func _memo_for(tool_key: String) -> Dictionary:
	return _lastDefaults.get(tool_key, {})

func place_at(z_abs: float, wx: float, wy: float) -> void:
	var idx := _level_index_at(z_abs)
	_level = idx
	var lz := clampf(z_abs - _level_base(idx), 120.0, _level_span_of(idx) - 120.0)
	var lvl: Dictionary = pack["levels"][idx]
	var hw := float(C.HALF_W_PORTRAIT)
	var hh := float(C.HALF_H)
	wx = clampf(wx / kx(), -hw, hw)   # monde → NOMINAL (proportions)
	wy = clampf(wy, -hh, hh)
	var id := _fresh_id(_tool)   # id UNIQUE (compteur) — l'ancien schéma ms-ticks collisionnait sur des poses rapprochées
	# UN SEUL MUR par tranche : pas de mur-sur-mur (on refuse le doublon à la même profondeur).
	if _tool == "gate":
		for eg in lvl["gates"]:
			if absf(float(eg["z"]) - lz) < 160.0:
				if _status != null:
					_status.text = "Un mur est déjà à cette profondeur — recule/avance pour en poser un autre"
				return
	if not _painting:
		push_undo()   # en session de PEINTURE, l'undo unique est posé par begin_paint()
	match _tool:
		"gate":
			# MUR PLEIN (aucune ouverture) → tu ajoutes les trous avec l'outil Ouverture.
			var gd := {"id": id, "z": lz, "holes": [], "opaque": true}
			gd.merge(_memo_for("gate"), true)
			lvl["gates"].append(EditorLevel.normalize_level({"gates": [gd]}, idx)["gates"][0])
		"cube":
			# CUBE = case pleine (taille d'une case de la grille). C'est un obstacle bloc.
			var cw := 2.0 * float(C.HALF_W) / float(C.EDITOR_GCOLS)
			var chh := 2.0 * float(C.HALF_H) / float(C.EDITOR_GROWS)
			for eo in lvl["obstacles"]:   # pas de DOUBLON sur la même case (repasser en peinture = no-op)
				if absf(float(eo["z"]) - lz) < 1.0 and absf(float(eo["x"]) - wx) < cw * 0.4 and absf(float(eo["y"]) - wy) < chh * 0.4:
					return
			var od := {"id": id, "z": lz, "x": wx, "y": wy, "w": cw, "h": chh, "d": minf(cw, chh), "kind": "block", "hp": 3, "cube": true}
			od.merge(_memo_for("cube"), true)
			od["x"] = wx; od["y"] = wy; od["z"] = lz   # la POSITION reste celle du tap
			lvl["obstacles"].append(EditorLevel.normalize_level({"obstacles": [od]}, idx)["obstacles"][0])
		"loot":
			var pd := {"id": id, "z": lz, "x": wx, "y": wy, "kind": "life"}
			pd.merge(_memo_for("loot"), true)
			pd["x"] = wx; pd["y"] = wy; pd["z"] = lz
			lvl["powerups"].append(EditorLevel.normalize_level({"powerups": [pd]}, idx)["powerups"][0])
		"magnet":
			var md := {"id": id, "z": lz, "side": _nearest_side(wx, wy), "x": wx, "y": wy, "zr": 260.0, "strength": 720.0}
			md.merge(_memo_for("magnet"), true)
			md["x"] = wx; md["y"] = wy; md["z"] = lz
			lvl["magnets"].append(EditorLevel.normalize_level({"magnets": [md]}, idx)["magnets"][0])
		"finish":
			# UNE seule ligne d'arrivée par niveau : re-poser = la DÉPLACER (jamais deux arches)
			if not lvl["finishes"].is_empty():
				lvl["finishes"][0]["z"] = lz
			else:
				lvl["finishes"].append(EditorLevel.normalize_level({"finishes": [{"id": id, "z": lz}]}, idx)["finishes"][0])
	# PLACEMENT = simple DÉPOSE : PAS d'auto-sélection → l'inspecteur ne s'ouvre pas par-dessus la vue,
	# on enchaîne les poses librement. L'édition (creuser/déplacer/tourner) passe par l'outil Sélection.
	_selection = {"kind": "", "id": ""}
	_holeSel = -1
	_apply_pack()
	_refresh_all()
	if _status != null:
		var l: Dictionary = pack["levels"][idx]
		_status.text = "+ %s posé — niv %d : %d murs, %d obs, %d loot" % [_tool_label(_tool), idx + 1, l["gates"].size(), l["obstacles"].size(), l["powerups"].size()]

## Sélectionne une entité (potentiellement dans un autre niveau que le courant).
func set_selection(level_index: int, kind: String, id: String) -> void:
	_level = clampi(level_index, 0, pack["levels"].size() - 1)
	_selection = {"kind": kind, "id": id}
	_multiSel = []   # sélection simple = dissout le groupe
	_holeSel = -1
	# (demande David : la sélection n'ouvre PLUS le panneau — la pilule s'allume, on l'ouvre soi-même)
	_refresh_all()

## Change l'élément PRINCIPAL sans dissoudre le groupe (saisie d'un membre pour déplacer le groupe).
func set_primary_in_group(kind: String, id: String) -> void:
	_selection = {"kind": kind, "id": id}
	_holeSel = -1

func clear_selection() -> void:
	_selection = {"kind": "", "id": ""}
	_multiSel = []
	_holeSel = -1
	_refresh_all()

# ------------------------------------------------------------------- multi-sélection (marquee)
## Base z ABSOLUE d'un niveau (longueurs PAR NIVEAU cumulées ; formule standard si pas de moteur).
func _level_base(idx := -1) -> float:
	var i := _level if idx < 0 else idx
	if game != null:
		return game.editor_level_base(i)
	return float(i) * C.STAGE_SPAN

## LONGUEUR du niveau (lue dans le pack de TRAVAIL — à jour immédiatement après un réglage).
func _level_span_of(idx := -1) -> float:
	var i := clampi(_level if idx < 0 else idx, 0, pack["levels"].size() - 1)
	return float((pack["levels"][i] as Dictionary).get("span", C.STAGE_SPAN))

## Index du niveau contenant le z absolu.
func _level_index_at(z_abs: float) -> int:
	if game != null:
		return clampi(game.stage_index_at(z_abs), 0, pack["levels"].size() - 1)
	return clampi(int(floor(z_abs / C.STAGE_SPAN)), 0, pack["levels"].size() - 1)

func multi_active() -> bool:
	return _multiSel.size() > 1

func multi_selection() -> Array:
	return _multiSel

## Sélectionne un GROUPE (résultat du rectangle de sélection). Le 1er devient l'élément principal.
func set_multi_selection(sels: Array) -> void:
	_multiSel = sels
	_holeSel = -1
	if sels.size() > 0:
		_selection = {"kind": String(sels[0]["kind"]), "id": String(sels[0]["id"])}
	else:
		_selection = {"kind": "", "id": ""}
	_refresh_all()
	if _status != null and sels.size() > 1:
		_status.text = "%d éléments sélectionnés — déplace, duplique, ou « Sauver comme motif »" % sels.size()

## Toutes les entités de la multi-sélection (dictionnaires du pack, mutables).
func _multi_entities() -> Array:
	var out: Array = []
	var lvl := _current_level()
	for s in _multiSel:
		var arr := _arr_key(String(s["kind"]))
		if arr == "":
			continue
		for e in lvl[arr]:
			if String(e["id"]) == String(s["id"]):
				out.append({"kind": String(s["kind"]), "e": e})
				break
	return out

func selected_entity():
	return _selected_entity()

func selected_gate():
	if _selection["kind"] != "gate":
		return null
	return _selected_entity()

func is_selected(kind: String, id: String) -> bool:
	return _selection["kind"] == kind and _selection["id"] == id

func hole_sel() -> int:
	return _holeSel

func set_hole_sel(i: int) -> void:
	_holeSel = i
	_refresh_inspector()   # les gizmos 3D (editor3d) se reconstruisent chaque frame

## Ajoute une OUVERTURE au mur sélectionné (coords monde), la sous-sélectionne. Renvoie son index.
func gate_add_hole(cx: float, cy: float, half_w: float, half_h: float) -> int:
	var g = selected_gate()
	if g == null:
		return -1
	push_undo()
	g["holes"].append({
		"x": clampf(cx, -float(C.HALF_W), float(C.HALF_W)), "y": clampf(cy, -float(C.HALF_H), float(C.HALF_H)),
		"w": clampf(half_w * 2.0, 60.0, float(C.HALF_W_PORTRAIT) * 2.0), "h": clampf(half_h * 2.0, 60.0, float(C.HALF_H_PORTRAIT) * 2.0),
		"mode": "fixed", "axis": "x", "period": 3.0, "amp": 160.0, "phase": 0.0,
	})
	_holeSel = g["holes"].size() - 1
	_apply_pack()
	_refresh_all()
	return _holeSel

## OUTIL OUVERTURE : ajoute une ouverture sur un mur DONNÉ, à l'endroit tapé, SANS changer la sélection
## (pas d'inspecteur qui s'ouvre). Renvoie true si le mur existe.
## PROPORTIONS : facteur monde/nominal (iPad 315/360, iPhone 221/360, nominal 1). Les POSITIONS x du
## pack vivent en espace 360 ; l'éditeur convertit à ses frontières monde↔pack (lecture ×k, écriture ÷k).
func kx() -> float:
	return float(C.HALF_W) / float(C.HALF_W_PORTRAIT)

func set_status(msg: String) -> void:
	if _status != null:
		_status.text = msg

func add_hole_to_gate(li: int, gid: String, cx: float, cy: float, half_w: float, half_h: float, gz := -1.0) -> bool:
	if li < 0 or li >= pack["levels"].size():
		return false
	cx = cx / kx()   # monde → NOMINAL
	for g in pack["levels"][li]["gates"]:
		if String(g["id"]) == gid:
			# PAS DE DOUBLON : un trou quasi identique au même endroit = no-op (double événement tactile, etc.)
			for eh in g["holes"]:
				if absf(float(eh["x"]) - cx) < 4.0 and absf(float(eh["y"]) - cy) < 4.0 and absf(float(eh["w"]) - half_w * 2.0) < 4.0:
					set_hole_sel(g["holes"].find(eh))
					return true
			push_undo()
			g["holes"].append({
				"x": clampf(cx, -float(C.HALF_W_PORTRAIT), float(C.HALF_W_PORTRAIT)), "y": clampf(cy, -float(C.HALF_H), float(C.HALF_H)),
				"w": clampf(half_w * 2.0, 60.0, float(C.HALF_W_PORTRAIT) * 2.0), "h": clampf(half_h * 2.0, 60.0, float(C.HALF_H_PORTRAIT) * 2.0),
				"mode": "fixed", "axis": "x", "period": 3.0, "amp": 160.0, "phase": 0.0,
			})
			_apply_pack()
			if _status != null:
				# NOMME le mur percé (z) → on SAIT sur quel mur le trou est parti
				_status.text = "+ Ouverture sur MUR z=%d — il a %d trou(s)" % [int(gz if gz >= 0.0 else float(g["z"])), g["holes"].size()]
			return true
	return false

## Déplace l'ouverture sous-sélectionnée (coords monde).
func gate_move_hole(cx: float, cy: float) -> void:
	var g = selected_gate()
	if g == null or _holeSel < 0 or _holeSel >= g["holes"].size():
		return
	var h = g["holes"][_holeSel]
	h["x"] = clampf(cx, -float(C.HALF_W), float(C.HALF_W))
	h["y"] = clampf(cy, -float(C.HALF_H), float(C.HALF_H))
	_apply_pack()
	_refresh_inspector()

## Supprime l'ouverture sous-sélectionnée (garde au moins UNE ouverture par mur).
func gate_delete_hole() -> void:
	var g = selected_gate()
	if g == null or g["holes"].is_empty() or _holeSel < 0 or _holeSel >= g["holes"].size():
		return
	push_undo()
	g["holes"].remove_at(_holeSel)
	# Supprimer la DERNIÈRE ouverture est LÉGAL : le mur redevient PLEIN (l'ancienne garde « min 1 »
	# faisait un no-op silencieux → l'utilisateur finissait par supprimer LE MUR entier, cf. retour David).
	_holeSel = mini(_holeSel, g["holes"].size() - 1)
	_apply_pack()
	_refresh_all()
	if _status != null:
		_status.text = "Ouverture supprimée" + (" — mur redevenu PLEIN (lint rouge si infranchissable)" if g["holes"].is_empty() else "")

func _add_hole_centered() -> void:
	gate_add_hole(0.0, 0.0, 110.0, 100.0)

# ------------------------------------------------------------------- gestes (pinch = taille, twist = rotation)
func set_obstacle_size(w: float, h: float) -> void:
	if _selection["kind"] != "obstacle":
		return
	var e = _selected_entity()
	if e == null:
		return
	e["w"] = clampf(w, 40.0, float(C.HALF_W_PORTRAIT) * 2.0)
	e["h"] = clampf(h, 40.0, float(C.HALF_H_PORTRAIT) * 2.0)
	_apply_pack()
	_refresh_inspector()

func set_obstacle_angle(deg: float) -> void:
	if _selection["kind"] != "obstacle":
		return
	var e = _selected_entity()
	if e == null:
		return
	e["angle"] = fmod(deg + 720.0, 360.0)
	_apply_pack()
	_refresh_inspector()

func set_gate_size(w: float, h: float) -> void:
	if _selection["kind"] != "gate":
		return
	var e = _selected_entity()
	if e == null:
		return
	e["w"] = clampf(w, 40.0, float(C.HALF_W_PORTRAIT) * 2.0)
	e["h"] = clampf(h, 40.0, float(C.HALF_H_PORTRAIT) * 2.0)
	_apply_pack()
	_refresh_inspector()

func set_gate_position(x: float, y: float) -> void:
	if _selection["kind"] != "gate":
		return
	var e = _selected_entity()
	if e == null:
		return
	var hw := float(C.HALF_W_PORTRAIT)
	var hh := float(C.HALF_H_PORTRAIT)
	e["x"] = clampf(x / kx(), -hw, hw)   # monde → NOMINAL (proportions)
	e["y"] = clampf(y, -hh, hh)
	_apply_pack()
	_refresh_inspector()

func set_hole_size(w: float, h: float) -> void:
	var g = selected_gate()
	if g == null or _holeSel < 0 or _holeSel >= g["holes"].size():
		return
	var hh = g["holes"][_holeSel]
	hh["w"] = clampf(w, 60.0, float(C.HALF_W_PORTRAIT) * 2.0)
	hh["h"] = clampf(h, 60.0, float(C.HALF_H_PORTRAIT) * 2.0)
	_apply_pack()
	_refresh_inspector()

## Déplace la sélection EN PROFONDEUR (Z), mur ou objet, clampé dans le niveau courant.
## NE reconstruit PAS l'inspecteur (sinon le bouton maintenu serait détruit → hold cassé).
## Multi-sélection : tout le GROUPE avance/recule ensemble.
func nudge_selected_z(dz: float) -> void:
	if multi_active():
		for me in _multi_entities():
			var ge: Dictionary = me["e"]
			ge["z"] = clampf(float(ge["z"]) + dz, 120.0, _level_span_of() - 120.0)
		_apply_pack()
		return
	var e = _selected_entity()
	if e == null:
		return
	e["z"] = clampf(float(e["z"]) + dz, 120.0, _level_span_of() - 120.0)
	_apply_pack()

## Déplace la sélection (X/Y) sur son plan (obstacle/loot : x,y ; aimant : mur le plus proche).
## Multi-sélection : le groupe SUIT (delta appliqué à chaque élément, murs exclus du xy).
func move_selected_world(wx: float, wy: float) -> void:
	var e = _selected_entity()
	if e == null:
		return
	var hw := float(C.HALF_W_PORTRAIT)
	var hh := float(C.HALF_H)
	wx = clampf(wx / kx(), -hw, hw)   # monde → NOMINAL (proportions)
	wy = clampf(wy, -hh, hh)
	if multi_active() and _selection["kind"] in ["obstacle", "loot"]:
		var dx := wx - float(e.get("x", 0.0))
		var dy := wy - float(e.get("y", 0.0))
		for me in _multi_entities():
			if String(me["kind"]) in ["obstacle", "loot"]:
				var ge: Dictionary = me["e"]
				ge["x"] = clampf(float(ge["x"]) + dx, -hw, hw)
				ge["y"] = clampf(float(ge["y"]) + dy, -hh, hh)
		_apply_pack()
		_refresh_inspector()
		return
	match _selection["kind"]:
		"obstacle", "loot":
			e["x"] = wx
			e["y"] = wy
		"gate":
			if _holeSel >= 0 and _holeSel < e["holes"].size():
				e["holes"][_holeSel]["x"] = wx
				e["holes"][_holeSel]["y"] = wy
			else:
				e["x"] = wx
				e["y"] = wy
		"magnet":
			e["side"] = _nearest_side(wx, wy)
	_apply_pack()
	_refresh_inspector()

## Ouvre/redimensionne le TROU du mur sélectionné (rubber-band en coords monde).
func resize_gate_hole(cx: float, cy: float, half_w: float, half_h: float) -> void:
	var g = selected_gate()
	if g == null or _holeSel < 0 or _holeSel >= g["holes"].size():
		return
	var h = g["holes"][_holeSel]
	h["x"] = clampf(cx, -float(C.HALF_W), float(C.HALF_W))
	h["y"] = clampf(cy, -float(C.HALF_H), float(C.HALF_H))
	h["w"] = clampf(half_w * 2.0, 60.0, float(C.HALF_W_PORTRAIT) * 2.0)
	h["h"] = clampf(half_h * 2.0, 60.0, float(C.HALF_H_PORTRAIT) * 2.0)
	_apply_pack()
	_refresh_inspector()

func delete_selection() -> void:
	_delete_selected()

## z absolu du plan de placement (BUILD_AHEAD devant le joueur) — informatif pour le HUD.
func set_depth_readout(z_abs: float) -> void:
	if _depth_label != null:
		var idx := _level_index_at(z_abs) + 1
		_depth_label.text = "Niv %d   z %d" % [idx, int(z_abs)]

# ------------------------------------------------------------------- activation / visibilité
func _set_active(v: bool) -> void:
	active = v
	scrub_dir = 0
	_menuOpen = false
	_set_visible(active)
	if active:
		if game != null:
			if String(game.status) in ["title", "intro", "gameover", "win"]:
				game.status = "ready"   # vue de JEU (pas la vue titre à l'épaule) pendant l'édition
			game.set_editor_pack(pack)
			game.editor_rebuild()
		_refresh_all()

func _set_visible(v: bool) -> void:
	visible = v
	if _topBar != null: _topBar.visible = v
	if _bottomBar != null: _bottomBar.visible = v
	if _menuPanel != null: _menuPanel.visible = v and _menuOpen
	_update_inspector_visible()

func _update_inspector_visible() -> void:
	var want: bool = active and not _menuOpen and _selection["kind"] != ""
	if _inspectorPanel != null:
		_inspectorPanel.visible = want and not _inspectorCollapsed
	if _pillBtn != null:
		_pillBtn.visible = want
		_pillBtn.text = "<" if _inspectorCollapsed else ">"
		# pilule DORÉE quand un objet est sélectionné panneau fermé → « des propriétés t'attendent ici »
		_pillBtn.modulate = Color(1.0, 0.82, 0.25) if (_inspectorCollapsed and _selected_entity() != null) else Color(1, 1, 1)
		var pw: float = -_inspectorPanel.offset_left if _inspectorPanel != null else 300.0
		if _inspectorCollapsed:
			_pillBtn.offset_left = -(38.0 * _s + 8.0)
			_pillBtn.offset_right = -8.0
		else:
			_pillBtn.offset_left = -(pw + 38.0 * _s)
			_pillBtn.offset_right = -(pw + 2.0)
		_pillBtn.offset_top = -55.0 * _s
		_pillBtn.offset_bottom = 55.0 * _s

# ------------------------------------------------------------------- construction UI
func _build_ui() -> void:
	_build_top_bar()
	_build_bottom_bar()
	_build_inspector()
	_build_pill()
	_build_menu_panel()

func _panel_style() -> StyleBoxFlat:
	# Look « à la Apple » : dalle translucide sombre, coins bien arrondis, liseré discret (frosted).
	var style := StyleBoxFlat.new()
	style.bg_color = Color(0.04, 0.05, 0.08, 0.66)
	style.border_color = Color(1.0, 1.0, 1.0, 0.10)
	style.set_border_width_all(1)
	style.set_corner_radius_all(18)
	style.set_content_margin_all(10)
	style.shadow_color = Color(0, 0, 0, 0.35)
	style.shadow_size = 10
	return style

## Emoji-icône par outil (barre d'outils en icônes, plus de texte).
func _tool_icon(t: String) -> String:
	match t:
		"select": return "✋"
		"cube": return "🧊"
		"gate": return "🧱"
		"hole": return "🕳"
		"loot": return "🎁"
		"magnet": return "🧲"
	return "•"

## Un OUTIL = grosse icône (toggle) + petit libellé dessous, façon barre iOS. L'actif est surligné.
func _tool_item(t: String) -> Control:
	var col := VBoxContainer.new()
	col.alignment = BoxContainer.ALIGNMENT_CENTER
	col.add_theme_constant_override("separation", 0)
	col.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var b := Button.new()
	b.toggle_mode = true
	b.focus_mode = Control.FOCUS_NONE
	b.custom_minimum_size = Vector2(0, 52 * _s)
	b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	b.add_theme_stylebox_override("normal", _tool_btn_style(false))
	b.add_theme_stylebox_override("hover", _tool_btn_style(false))
	b.add_theme_stylebox_override("pressed", _tool_btn_style(true))
	b.add_theme_stylebox_override("focus", _tool_btn_style(true))
	b.pressed.connect(_choose_tool.bind(t))
	var ic := IconView.new()
	ic.kind = t
	ic.mouse_filter = Control.MOUSE_FILTER_IGNORE
	ic.set_anchors_preset(Control.PRESET_FULL_RECT)
	b.add_child(ic)
	_toolButtons[t] = b
	col.add_child(b)
	var lab := Label.new()
	lab.text = _tool_label(t).replace("◎ ", "")
	lab.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	# ÉCRAN ÉTROIT (iPhone) : le label ne doit JAMAIS imposer une largeur min à la barre (8 outils) —
	# clip + min 0, sinon la rangée déborde et Arrivée/Gomme sortent de l'écran.
	lab.clip_text = true
	lab.custom_minimum_size = Vector2(0, 0)
	lab.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	lab.add_theme_font_size_override("font_size", int(12 * _s))
	lab.add_theme_color_override("font_color", Color(0.75, 0.82, 0.95, 0.9))
	col.add_child(lab)
	return col

func _tool_btn_style(active: bool) -> StyleBoxFlat:
	var s := StyleBoxFlat.new()
	s.bg_color = Color(0.20, 0.62, 1.0, 0.85) if active else Color(1, 1, 1, 0.06)
	s.set_corner_radius_all(12)
	s.set_content_margin_all(4)
	return s

func _mk_panel() -> PanelContainer:
	var p := PanelContainer.new()
	p.mouse_filter = Control.MOUSE_FILTER_STOP
	p.add_theme_stylebox_override("panel", _panel_style())
	add_child(p)
	return p

## Petit bouton rond avec une ICÔNE DESSINÉE (kind). accent.a>0 → pastille colorée (action principale).
func _icon_button(kind: String, cb: Callable, accent := Color(0, 0, 0, 0)) -> Button:
	var b := Button.new()
	b.focus_mode = Control.FOCUS_NONE
	b.custom_minimum_size = Vector2(46 * _s, 44 * _s)
	var on := accent.a > 0.0
	var s := StyleBoxFlat.new()
	s.bg_color = Color(accent.r, accent.g, accent.b, 0.9) if on else Color(1, 1, 1, 0.07)
	s.set_corner_radius_all(11)
	s.set_content_margin_all(5)
	var sp := StyleBoxFlat.new()
	sp.bg_color = Color(accent.r, accent.g, accent.b, 1.0) if on else Color(1, 1, 1, 0.18)
	sp.set_corner_radius_all(11)
	sp.set_content_margin_all(5)
	b.add_theme_stylebox_override("normal", s)
	b.add_theme_stylebox_override("hover", s)
	b.add_theme_stylebox_override("pressed", sp)
	var ic := IconView.new()
	ic.kind = kind
	ic.mouse_filter = Control.MOUSE_FILTER_IGNORE
	ic.set_anchors_preset(Control.PRESET_FULL_RECT)
	b.add_child(ic)
	b.pressed.connect(cb)
	return b

func _build_top_bar() -> void:
	_topBar = _mk_panel()
	_topBar.set_anchors_preset(Control.PRESET_TOP_WIDE)
	_topBar.offset_left = 10; _topBar.offset_top = 8; _topBar.offset_right = -10
	_topBar.offset_bottom = 8 + 52 * _s
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 7)
	_topBar.add_child(row)
	row.add_child(_icon_button("menu", _toggle_menu))
	_level_label = Label.new()
	_level_label.clip_text = true
	_level_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_level_label.add_theme_font_size_override("font_size", int(13 * _s))
	row.add_child(_level_label)
	_status = Label.new()
	_status.clip_text = true
	_status.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_status.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_status.add_theme_font_size_override("font_size", int(12 * _s))
	_status.add_theme_color_override("font_color", Color(0.6, 0.85, 1.0, 0.85))
	row.add_child(_status)
	# ▶ : tap = tester le NIVEAU depuis son début · APPUI LONG = tester D'ICI (vies infinies)
	var play_btn := _icon_button("play", func():
		_test_level(Time.get_ticks_msec() - _playDownMs >= 450)
	, Color(0.20, 0.78, 0.42))
	play_btn.button_down.connect(func(): _playDownMs = Time.get_ticks_msec())
	row.add_child(play_btn)
	row.add_child(_icon_button("save", _save_pack))
	row.add_child(_icon_button("close", _quit_run, Color(0.95, 0.32, 0.30)))

func _build_bottom_bar() -> void:
	_bottomBar = _mk_panel()
	_bottomBar.set_anchors_preset(Control.PRESET_BOTTOM_WIDE)
	_bottomBar.offset_left = 10; _bottomBar.offset_right = -10
	_bottomBar.offset_top = -(176 * _s + 22); _bottomBar.offset_bottom = -8
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 6)
	_bottomBar.add_child(col)

	# Ligne 1 : OUTILS en icônes (icône + petit libellé, actif surligné)
	var tools := HBoxContainer.new()
	tools.add_theme_constant_override("separation", 4)
	col.add_child(tools)
	for t in ["select", "cube", "gate", "hole", "loot", "magnet", "finish", "erase"]:
		tools.add_child(_tool_item(t))

	# Ligne 2 : NAVIGATION en profondeur (chevrons maintien) — commande principale, gros boutons.
	var nav := HBoxContainer.new()
	nav.add_theme_constant_override("separation", 8)
	col.add_child(nav)
	nav.add_child(_hold_button("chev_l", -1))
	var jprev := _button("|<", func(): _jump_gate(-1), 54)   # SAUT au mur précédent
	nav.add_child(jprev)
	_depth_label = Label.new()
	_depth_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_depth_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_depth_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_depth_label.add_theme_font_size_override("font_size", int(15 * _s))
	_depth_label.add_theme_color_override("font_color", Color(1.0, 0.85, 0.4))
	nav.add_child(_depth_label)
	var jnext := _button(">|", func(): _jump_gate(1), 54)   # SAUT au mur suivant
	nav.add_child(jnext)
	nav.add_child(_hold_button("chev_r", 1))

	# Ligne 3 : ACTIONS — annuler/refaire · rapide · (spacer) · niveau −/+
	var act := HBoxContainer.new()
	act.add_theme_constant_override("separation", 8)
	col.add_child(act)
	_undoBtn = _icon_button("undo", undo)
	_redoBtn = _icon_button("redo", redo)
	act.add_child(_undoBtn)
	act.add_child(_redoBtn)
	act.add_child(_vsep())
	var boost := CheckButton.new()
	boost.text = "Rapide"
	boost.focus_mode = Control.FOCUS_NONE
	boost.add_theme_font_size_override("font_size", int(13 * _s))
	boost.toggled.connect(func(v: bool): scrub_fast = v)
	act.add_child(boost)
	var spacer := Control.new()
	spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	act.add_child(spacer)
	# PAGER DE NIVEAUX : < 2/7 [T] > — sauter au niveau précédent/suivant en 1 tap, statut visible
	act.add_child(_button("<", func(): goto_level_index(_level - 1), 46))
	_level_pager = Label.new()
	_level_pager.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_level_pager.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_level_pager.custom_minimum_size = Vector2(84 * _s, 0)
	_level_pager.add_theme_font_size_override("font_size", int(13 * _s))
	act.add_child(_level_pager)
	act.add_child(_button(">", func(): goto_level_index(_level + 1), 46))
	act.add_child(_vsep())
	# NIVEAU : − (supprime le niveau courant) / + (ajoute un niveau) — paire symétrique
	act.add_child(_button("Niv −", _delete_level, 66))
	act.add_child(_button("Niv +", _add_level, 66))

## Fin séparateur vertical (respiration entre groupes de la barre du bas).
func _vsep() -> Control:
	var sep := Panel.new()
	sep.custom_minimum_size = Vector2(2, 30 * _s)
	var st := StyleBoxFlat.new()
	st.bg_color = Color(1, 1, 1, 0.12)
	sep.add_theme_stylebox_override("panel", st)
	return sep

func _hold_button(kind: String, dir: int) -> Button:
	var b := Button.new()
	b.focus_mode = Control.FOCUS_NONE
	b.custom_minimum_size = Vector2(84 * _s, 48 * _s)
	var s := StyleBoxFlat.new()
	s.bg_color = Color(1, 1, 1, 0.07); s.set_corner_radius_all(11); s.set_content_margin_all(4)
	var sp := StyleBoxFlat.new()
	sp.bg_color = Color(0.20, 0.62, 1.0, 0.8); sp.set_corner_radius_all(11); sp.set_content_margin_all(4)
	b.add_theme_stylebox_override("normal", s)
	b.add_theme_stylebox_override("hover", s)
	b.add_theme_stylebox_override("pressed", sp)
	var ic := IconView.new()
	ic.kind = kind
	ic.mouse_filter = Control.MOUSE_FILTER_IGNORE
	ic.set_anchors_preset(Control.PRESET_FULL_RECT)
	b.add_child(ic)
	b.button_down.connect(func(): scrub_dir = dir)
	b.button_up.connect(func():
		if scrub_dir == dir:
			scrub_dir = 0
	)
	return b

## Bouton maintien qui déplace la SÉLECTION en profondeur (Z) tant qu'il est pressé.
func _z_hold_button(text: String, dir: int) -> Button:
	var b := Button.new()
	b.text = text
	b.focus_mode = Control.FOCUS_NONE
	b.custom_minimum_size = Vector2(0, 44)
	b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	b.add_theme_font_size_override("font_size", int(13 * _s))
	b.clip_text = true
	b.button_down.connect(func():
		push_undo()
		z_nudge_dir = dir
	)
	b.button_up.connect(func():
		if z_nudge_dir == dir:
			z_nudge_dir = 0
	)
	return b

func _build_inspector() -> void:
	_inspectorPanel = _mk_panel()
	_inspectorPanel.set_anchors_preset(Control.PRESET_CENTER_RIGHT)
	_inspectorPanel.anchor_top = 0.0
	_inspectorPanel.anchor_bottom = 1.0
	# LARGEUR RESPONSIVE : jamais plus étroite que 46 % de l'écran (sinon les rangées débordent = tronqué),
	# jamais plus large que 62 %. Le calcul 230*_s seul était trop étroit en points logiques iPad.
	var vpw := get_viewport().get_visible_rect().size.x
	# 44 % d'écran max utile : assez pour tout lire (typo inspecteur réduite ci-dessous), assez étroit
	# pour continuer à TOUCHER la scène à côté (retour David : « le menu me gêne en jeu »).
	var pw := clampf(maxf(230.0 * _s + 40.0, vpw * 0.44), 260.0, vpw * 0.50)
	_inspectorPanel.offset_left = -pw
	# TYPO dédiée à l'inspecteur (cascade sur tous ses enfants) : plus compacte que le thème global.
	var ith := Theme.new()
	ith.default_font_size = int(13 * _s)
	_inspectorPanel.theme = ith
	_inspectorPanel.offset_right = -8
	_inspectorPanel.offset_top = 20 + 56 * _s
	_inspectorPanel.offset_bottom = -(176 * _s + 30)
	var marg := MarginContainer.new()   # marge interne (le contenu ne colle plus au bord de l'écran)
	marg.add_theme_constant_override("margin_left", 12)
	marg.add_theme_constant_override("margin_right", 16)
	marg.add_theme_constant_override("margin_top", 8)
	marg.add_theme_constant_override("margin_bottom", 8)
	_inspectorPanel.add_child(marg)
	var scroll := ScrollContainer.new()
	scroll.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED   # force les rangées À LA LARGEUR du panneau
	marg.add_child(scroll)
	_inspector = VBoxContainer.new()
	_inspector.add_theme_constant_override("separation", 6)
	_inspector.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(_inspector)

## POIGNÉE latérale du panneau : onglet vertical toujours visible (si sélection) — tap = cacher/montrer.
## Ouverte : collée au bord GAUCHE du panneau (« > » = replier). Repliée : au bord droit de l'écran (« < »).
func _build_pill() -> void:
	_pillBtn = Button.new()
	_pillBtn.focus_mode = Control.FOCUS_NONE
	_pillBtn.add_theme_font_size_override("font_size", int(20 * _s))
	_pillBtn.pressed.connect(func():
		_inspectorCollapsed = not _inspectorCollapsed
		_update_inspector_visible()
	)
	_pillBtn.set_anchors_preset(Control.PRESET_CENTER_RIGHT)
	_pillBtn.visible = false
	add_child(_pillBtn)

func _build_menu_panel() -> void:
	_menuPanel = _mk_panel()
	_menuPanel.set_anchors_preset(Control.PRESET_FULL_RECT)
	_menuPanel.offset_left = 12; _menuPanel.offset_top = 74
	_menuPanel.offset_right = -12; _menuPanel.offset_bottom = -12
	var root := VBoxContainer.new()
	root.add_theme_constant_override("separation", 8)
	_menuPanel.add_child(root)
	var head := HBoxContainer.new()
	root.add_child(head)
	var t := Label.new()
	t.text = "ATELIER LEVELS"
	t.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(t)
	head.add_child(_button("Fermer", _toggle_menu, 100))
	_tabs = TabContainer.new()
	_tabs.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	root.add_child(_tabs)
	_build_levels_tab()
	_build_objects_tab()
	_build_motifs_tab()
	_build_theme_tab()
	_build_data_tab()

func _build_levels_tab() -> void:
	var tab := VBoxContainer.new()
	tab.name = "Niveaux"
	tab.add_theme_constant_override("separation", 8)
	_tabs.add_child(tab)
	var pack_row := HBoxContainer.new()
	tab.add_child(pack_row)
	pack_row.add_child(_label("Pack"))
	_pack_title = LineEdit.new()
	_pack_title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_pack_title.text_changed.connect(func(t: String):
		if not _refreshing:
			pack["title"] = t
			_apply_pack()
	)
	pack_row.add_child(_pack_title)
	_level_list = ItemList.new()
	_level_list.custom_minimum_size = Vector2(0, 420)
	_level_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_level_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_level_list.item_selected.connect(func(i: int): _select_level(i))
	tab.add_child(_level_list)
	var name_row := HBoxContainer.new()
	tab.add_child(name_row)
	name_row.add_child(_label("Nom"))
	_level_name = LineEdit.new()
	_level_name.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_level_name.text_changed.connect(func(t: String):
		if not _refreshing:
			_current_level()["name"] = t
			_apply_pack()
			_refresh_level_list()
	)
	name_row.add_child(_level_name)
	var actions := GridContainer.new()
	actions.columns = 3
	actions.add_theme_constant_override("h_separation", 8)
	actions.add_theme_constant_override("v_separation", 8)
	tab.add_child(actions)
	actions.add_child(_button("Ajouter", _add_level, 150))
	actions.add_child(_button("Dupliquer", _duplicate_level, 150))
	actions.add_child(_button("Supprimer", _delete_level, 150))
	actions.add_child(_button("Monter", func(): _move_level(-1), 150))
	actions.add_child(_button("Descendre", func(): _move_level(1), 150))
	actions.add_child(_button("Aller", _goto_level, 150))
	_clearBtn = _button("Vider", _clear_level_pressed, 150)
	actions.add_child(_clearBtn)
	actions.add_child(_button("Valider", _validate_level, 150))   # (ASCII : les glyphes spéciaux ne rendent pas sur iOS)
	_summary = Label.new()
	_summary.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_summary.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	tab.add_child(_summary)

## OUTLINER : liste de TOUS les éléments du niveau courant. Tap sur une ligne = sélectionne + cadre la caméra.
func _build_objects_tab() -> void:
	var tab := VBoxContainer.new()
	tab.name = "Objets"
	tab.add_theme_constant_override("separation", 8)
	_tabs.add_child(tab)
	tab.add_child(_label("Éléments du niveau (tape pour sélectionner)"))
	# FILTRE par type : retrouver un élément dans un gros niveau en 1 tap
	var filt := HBoxContainer.new()
	filt.add_theme_constant_override("separation", 5)
	for pair in [["Tous", ""], ["Murs", "gate"], ["Cubes", "obstacle"], ["Loots", "loot"], ["Aimants", "magnet"]]:
		var fk: String = pair[1]
		filt.add_child(_button(String(pair[0]), func():
			_entityFilter = fk
			_rebuild_entity_list()
		, 92))
	tab.add_child(filt)
	_entity_list = ItemList.new()
	_entity_list.custom_minimum_size = Vector2(0, 560)
	_entity_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_entity_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_entity_list.item_selected.connect(func(i: int): _pick_entity_row(i))
	tab.add_child(_entity_list)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	row.add_child(_button("Aller à l'élément", func(): _pick_entity_row(_entity_list.get_selected_items()[0] if _entity_list.get_selected_items().size() > 0 else -1), 200))
	row.add_child(_button("Supprimer", _delete_selected, 150))
	tab.add_child(row)

## reconstruit la liste depuis le niveau courant (murs, cubes, loots, aimants).
## _entityRows (DONNÉES) est TOUJOURS calculé ; le widget ItemList n'est mis à jour que s'il existe.
func _rebuild_entity_list() -> void:
	_entityRows.clear()
	var lvl := _current_level()
	var labels: Array = []
	for pair in [["gate", "gates"], ["obstacle", "obstacles"], ["loot", "powerups"], ["magnet", "magnets"], ["finish", "finishes"]]:
		var kind: String = pair[0]
		if _entityFilter != "" and kind != _entityFilter:
			continue   # filtre par type actif
		for e in lvl.get(pair[1], []):
			var z := int(round(float(e.get("z", 0.0))))
			_entityRows.append({"kind": kind, "id": String(e["id"])})
			var lint := "  [!] INFRANCHISSABLE" if kind == "gate" and _lintBad.has(String(e["id"])) else ""
			labels.append("%s  ·  z=%d  ·  %s%s" % [_tool_label(kind), z, String(e["id"]), lint])
	if _entity_list == null:
		return
	_entity_list.clear()
	for l in labels:
		_entity_list.add_item(l)
	for i in range(_entityRows.size()):
		if _entityRows[i]["kind"] == _selection["kind"] and _entityRows[i]["id"] == _selection["id"]:
			_entity_list.select(i)
			break

func _pick_entity_row(i: int) -> void:
	if i < 0 or i >= _entityRows.size():
		return
	var r: Dictionary = _entityRows[i]
	set_selection(_level, String(r["kind"]), String(r["id"]))
	# cadre la caméra sur l'élément (comme "Aller", mais pile sur sa profondeur)
	var e = _selected_entity()
	if game != null and e != null:
		var zabs := _level_base() + float(e.get("z", 0.0))
		game.playerZ = clampf(zabs - 820.0, 0.0, game.editor_span())   # 820 ≈ editor3d.BUILD_AHEAD (élément devant)
	_refresh_inspector()

## BIBLIOTHÈQUE DE MOTIFS : groupes réutilisables. « Estamper » pose le motif au curseur du couloir.
var _motif_list: ItemList
func _build_motifs_tab() -> void:
	var tab := VBoxContainer.new()
	tab.name = "Motifs"
	tab.add_theme_constant_override("separation", 8)
	_tabs.add_child(tab)
	tab.add_child(_label("Motifs sauvés (sélection → « Sauver comme MOTIF »)"))
	_motif_list = ItemList.new()
	_motif_list.custom_minimum_size = Vector2(0, 520)
	_motif_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_motif_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	tab.add_child(_motif_list)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	row.add_child(_button("Estamper au curseur", func():
		var sel := _motif_list.get_selected_items()
		if sel.size() > 0:
			stamp_motif(sel[0])
		elif _status != null:
			_status.text = "Choisis d'abord un motif dans la liste"
	, 220))
	row.add_child(_button("Supprimer", func():
		var sel := _motif_list.get_selected_items()
		if sel.size() > 0:
			delete_motif(sel[0])
	, 130))
	tab.add_child(row)

func _refresh_motif_list() -> void:
	if _motif_list == null:
		return
	_ensure_library()
	_motif_list.clear()
	for m in pack["library"]:
		_motif_list.add_item("%s   (%d éléments)" % [String(m.get("name", "Motif")), (m["items"] as Array).size()])

func _build_theme_tab() -> void:
	var tab := VBoxContainer.new()
	tab.name = "Thème"
	tab.add_theme_constant_override("separation", 8)
	_tabs.add_child(tab)
	_theme_box = VBoxContainer.new()
	_theme_box.add_theme_constant_override("separation", 6)
	var scroll := ScrollContainer.new()
	scroll.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.add_child(_theme_box)
	tab.add_child(scroll)

func _build_data_tab() -> void:
	var tab := VBoxContainer.new()
	tab.name = "Partager"
	tab.add_theme_constant_override("separation", 8)
	_tabs.add_child(tab)
	_json = TextEdit.new()
	_json.custom_minimum_size = Vector2(0, 520)
	_json.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_json.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_json.wrap_mode = TextEdit.LINE_WRAPPING_NONE
	tab.add_child(_json)
	var bar := GridContainer.new()
	bar.columns = 3
	bar.add_theme_constant_override("h_separation", 8)
	bar.add_theme_constant_override("v_separation", 8)
	tab.add_child(bar)
	# PARTAGE ENTRE JOUEURS : le pack part sur le serveur → CODE court à donner ; l'autre joueur
	# entre le code et les niveaux s'AJOUTENT à la suite de son pack (non destructif, Undo dispo).
	var share_row := HBoxContainer.new()
	share_row.add_theme_constant_override("separation", 6)
	share_row.add_child(_button("Partager à un ami", _share_pack, 190))
	_shareCode = LineEdit.new()
	_shareCode.placeholder_text = "CODE"
	_shareCode.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	share_row.add_child(_shareCode)
	share_row.add_child(_button("Importer ami", _import_code, 160))
	tab.add_child(share_row)
	bar.add_child(_button("Export JSON", _export_json, 150))
	bar.add_child(_button("Import JSON", _import_json, 150))
	bar.add_child(_button("Save fichier", _save_pack, 150))

	# PARTAGE HORS-LIGNE : copier/coller le pack complet via le presse-papier.
	var share := GridContainer.new()
	share.columns = 2
	share.add_theme_constant_override("h_separation", 8)
	share.add_theme_constant_override("v_separation", 8)
	tab.add_child(share)
	share.add_child(_button("Copier pack complet", _copy_clip, 230))
	share.add_child(_button("Coller pack complet", _paste_clip, 230))
	var hint := Label.new()
	hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	hint.text = "Le code court envoie le pack via le serveur. Le pack complet marche hors-ligne par presse-papier."
	hint.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	tab.add_child(hint)

# ------------------------------------------------------------------- widgets utilitaires
func _button(text: String, cb: Callable, min_w := 0.0) -> Button:
	var b := Button.new()
	b.text = text
	b.focus_mode = Control.FOCUS_NONE
	if min_w > 0.0:
		b.custom_minimum_size.x = min_w
	b.pressed.connect(cb)
	return b

func _label(text: String) -> Label:
	var l := Label.new()
	l.text = text
	l.custom_minimum_size.x = 84
	return l

func _tool_label(t: String) -> String:
	match t:
		"select": return "◎ Sélection"
		"cube": return "Cube"
		"gate": return "Mur"
		"hole": return "Ouverture"
		"obstacle": return "Cube"   # les obstacles SONT des cubes (case pleine)
		"loot": return "Loot"
		"magnet": return "Aimant"
		"finish": return "Arrivee"
		"erase": return "Gomme"
	return t

func _nearest_side(wx: float, wy: float) -> int:
	var hw := float(C.HALF_W)
	var hh := float(C.HALF_H)
	var d := {0: wx + hw, 1: hw - wx, 2: wy + hh, 3: hh - wy}   # 0 gauche 1 droite 2 haut 3 bas
	var best := 0
	var bestd: float = d[0]
	for k in [1, 2, 3]:
		if d[k] < bestd:
			bestd = d[k]; best = k
	return best

# ------------------------------------------------------------------- état / rafraîchissement
func _choose_tool(t: String) -> void:
	_tool = t
	_selection = {"kind": "", "id": ""}
	_refresh_all()

func _current_level() -> Dictionary:
	_level = clampi(_level, 0, pack["levels"].size() - 1)
	return pack["levels"][_level]

func _toggle_menu() -> void:
	_menuOpen = not _menuOpen
	if _menuPanel != null:
		_menuPanel.visible = active and _menuOpen
	_update_inspector_visible()
	if _menuOpen:
		_refresh_all()

func _refresh_all() -> void:
	if not active:
		return
	_refreshing = true
	var lvl := _current_level()
	if _level_label != null:
		_level_label.text = "%s   %d/%d" % [String(lvl["name"]), _level + 1, pack["levels"].size()]
	for t in _toolButtons:
		_toolButtons[t].button_pressed = (t == _tool)
	if _pack_title != null and not _pack_title.has_focus():
		_pack_title.text = String(pack.get("title", "Ricochey editor pack"))
	if _level_name != null and not _level_name.has_focus():
		_level_name.text = String(lvl["name"])
	if _undoBtn != null:
		_undoBtn.modulate = Color(1, 1, 1, 1) if can_undo() else Color(1, 1, 1, 0.35)
	if _redoBtn != null:
		_redoBtn.modulate = Color(1, 1, 1, 1) if can_redo() else Color(1, 1, 1, 0.35)
	if _level_pager != null:
		var pst := String(lvl.get("status", "brouillon"))
		_level_pager.text = "%d/%d %s" % [_level + 1, pack["levels"].size(), "[V]" if pst == "valide" else ("[T]" if pst == "teste" else "[.]")]
		_level_pager.add_theme_color_override("font_color", Color(0.5, 0.95, 0.55) if pst == "valide" else (Color(1.0, 0.8, 0.35) if pst == "teste" else Color(0.72, 0.76, 0.86)))
	_refresh_level_list()
	_rebuild_entity_list()
	_refresh_motif_list()
	_refresh_summary()
	_refresh_inspector()
	_refresh_theme()
	_refreshing = false

func _refresh_level_list() -> void:
	if _level_list == null:
		return
	var scroll := _level_list.get_v_scroll_bar().value
	_level_list.clear()
	for i in range(pack["levels"].size()):
		var lvl: Dictionary = pack["levels"][i]
		var stt := String(lvl.get("status", "brouillon"))
		var tag := "[V]" if stt == "valide" else ("[T]" if stt == "teste" else "[.]")   # brouillon/testé/validé
		var at := float(lvl.get("author_time", 0.0))
		var atxt := "   %ds" % int(round(at)) if at > 0.0 else ""   # temps auteur (dernier test complet)
		_level_list.add_item("%s %02d  %s   M:%d O:%d L:%d A:%d%s" % [
			tag, i + 1, String(lvl["name"]),
			lvl["gates"].size(), lvl["obstacles"].size(), lvl["powerups"].size(), lvl["magnets"].size(), atxt])
		var cc := Color(0.5, 0.95, 0.55) if stt == "valide" else (Color(1.0, 0.8, 0.35) if stt == "teste" else Color(0.72, 0.76, 0.86))
		_level_list.set_item_custom_fg_color(i, cc)
	if _level_list.item_count > 0:
		_level_list.select(_level)
	_level_list.get_v_scroll_bar().value = scroll

func _refresh_summary() -> void:
	if _summary == null:
		return
	var lvl := _current_level()
	_summary.text = "Niveau %d/%d — murs %d · obstacles %d · loots %d · aimants %d" % [
		_level + 1, pack["levels"].size(),
		lvl["gates"].size(), lvl["obstacles"].size(), lvl["powerups"].size(), lvl["magnets"].size()]

func _refresh_inspector() -> void:
	_update_inspector_visible()
	if _inspector == null:
		return
	for c in _inspector.get_children():
		c.queue_free()
	var e = _selected_entity()
	if e == null:
		return
	# ——— OUVERTURE SÉLECTIONNÉE : PANNEAU DÉDIÉ (l'ouverture est un OBJET à part entière, plus une
	# sous-section du mur). Son « Supprimer l'ouverture » ne touche JAMAIS le mur (retour David).
	if String(_selection["kind"]) == "gate" and _holeSel >= 0 and _holeSel < (e["holes"] as Array).size():
		_build_hole_inspector(e)
		return
	# (le repli du panneau se fait par la POIGNÉE latérale « > » — cf _build_pill)
	# MODE GROUPE : actions de masse uniquement (déplacer en profondeur, dupliquer, motif, supprimer).
	if multi_active():
		_inspector.add_child(_label("%d éléments sélectionnés" % _multiSel.size()))
		var gz := HBoxContainer.new()
		gz.add_theme_constant_override("separation", 6)
		gz.add_child(_z_hold_button("< Reculer", -1))
		gz.add_child(_z_hold_button("Avancer >", 1))
		_inspector.add_child(gz)
		_inspector.add_child(_button("Dupliquer le groupe", duplicate_selection, 200))
		var grep := HBoxContainer.new()
		grep.add_theme_constant_override("separation", 4)
		grep.add_child(_label("Répéter en Z"))
		grep.add_child(_button("×3", func(): repeat_selection(3), 62))
		grep.add_child(_button("×5", func(): repeat_selection(5), 62))
		_inspector.add_child(grep)
		_inspector.add_child(_button("Sauver comme MOTIF", save_selection_as_motif, 200))
		_inspector.add_child(_button("Supprimer le groupe", _delete_selected, 200))
		return
	_inspector.add_child(_label("%s  %s" % [_tool_label(_selection["kind"]), String(e["id"])]))
	# PROFONDEUR (Z) : bouger le mur/objet en avant/arrière (maintien). 2 boutons extensibles = jamais tronqué.
	var zrow := HBoxContainer.new()
	zrow.add_theme_constant_override("separation", 6)
	zrow.add_child(_z_hold_button("< Reculer", -1))
	zrow.add_child(_z_hold_button("Avancer >", 1))
	_inspector.add_child(zrow)
	match _selection["kind"]:
		"gate":
			_add_number(e, "z", "Position Z", 120, _level_span_of() - 120, 10)
			_add_number(e, "w", "Largeur X", 40, C.HALF_W_PORTRAIT * 2, 10)
			_add_number(e, "h", "Hauteur Y", 40, C.HALF_H_PORTRAIT * 2, 10)
			_add_number(e, "thick", "Profondeur Z", 40, 700, 10)
			_add_number(e, "x", "Décalage X", -C.HALF_W_PORTRAIT, C.HALF_W_PORTRAIT, 5)
			_add_number(e, "y", "Décalage Y", -C.HALF_H_PORTRAIT, C.HALF_H_PORTRAIT, 5)
			_add_option(e, "cover", "Forme rapide", EditorLevel.COVER_KINDS)
			_add_color(e, "color", "Couleur")
			_add_bool(e, "cassable", "Cassable")
			_add_number(e, "hp", "Coups à casser", 1, 60, 1)
			# OUVERTURES : simple liste de navigation — chaque ouverture s'édite dans SON panneau dédié.
			_inspector.add_child(_button("+ Ouverture", _add_hole_centered, 200))
			var holes: Array = e["holes"]
			if holes.size() > 0:
				var hrow := HBoxContainer.new()
				hrow.add_theme_constant_override("separation", 4)
				_inspector.add_child(hrow)
				for i in range(holes.size()):
					var idx := i
					var hb := _button("O%d" % (i + 1), func(): set_hole_sel(idx), 46)
					hrow.add_child(hb)
		"obstacle":
			# POSITION sur les 3 axes
			_add_number(e, "x", "Position X", -C.HALF_W_PORTRAIT, C.HALF_W_PORTRAIT, 5)
			_add_number(e, "y", "Position Y", -C.HALF_H_PORTRAIT, C.HALF_H_PORTRAIT, 5)
			_add_number(e, "z", "Position Z", 120, _level_span_of() - 120, 10)
			# TAILLE sur les 3 axes
			_add_number(e, "w", "Largeur X", 40, C.HALF_W_PORTRAIT * 2, 5)
			_add_number(e, "h", "Hauteur Y", 40, C.HALF_H_PORTRAIT * 2, 5)
			_add_number(e, "d", "Profondeur Z", 20, 900, 5)
			# ROTATION sur les 3 axes (le volume de collision suit exactement le visuel)
			_add_number(e, "rx", "Rot X° (bascule)", -180, 180, 5)
			_add_number(e, "ry", "Rot Y° (pivot)", -180, 180, 5)
			_add_number(e, "angle", "Rot Z° (roulis)", 0, 359, 5)
			_add_color(e, "color", "Couleur")
			_add_bool(e, "cassable", "Cassable")
			_add_number(e, "hp", "Coups à casser", 1, 60, 1)
			_add_option(e, "drop", "Lâche (si cassé)", [""] + EditorLevel.POWER_KINDS)
			_add_option(e, "shape", "Forme", EditorLevel.SHAPES)
			_add_option(e, "kind", "Type", EditorLevel.OBSTACLE_KINDS)
			# MODE DE MOUVEMENT : le choix change les champs affichés (comme le panneau Ouverture)
			var morow := HBoxContainer.new()
			morow.add_child(_label("Bouge"))
			var mob2 := OptionButton.new()
			mob2.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			for mo2 in EditorLevel.OBSTACLE_MODES:
				mob2.add_item(String(mo2))
			mob2.select(maxi(0, EditorLevel.OBSTACLE_MODES.find(String(e.get("mode", "fixed")))))
			mob2.item_selected.connect(func(i: int):
				push_undo()
				e["mode"] = mob2.get_item_text(i)
				_apply_pack()
				_refresh_inspector()
			)
			morow.add_child(mob2)
			_inspector.add_child(morow)
			match String(e.get("mode", "fixed")):
				"move_ab":
					# VA-ET-VIENT A→B : position de DÉPART = X/Y ci-dessus, ARRIVÉE = X2/Y2 (portes,
					# ascenseurs… comme dans le Light Corridor original), avec pauses aux extrémités.
					_add_number(e, "x2", "Arrivée X", -C.HALF_W_PORTRAIT, C.HALF_W_PORTRAIT, 5)
					_add_number(e, "y2", "Arrivée Y", -C.HALF_H_PORTRAIT, C.HALF_H_PORTRAIT, 5)
					_add_number(e, "travel_t", "Trajet (s)", 0.3, 20, 0.1)
					_add_number(e, "pause_t", "Pause aux bouts (s)", 0, 20, 0.1)
					_add_number(e, "phase", "Décalage (s)", 0, 20, 0.1)
				"move_x", "move_y":
					_add_number(e, "amp", "Amplitude", 0, 900, 5)
					_add_number(e, "speed", "Vitesse", 0.1, 9, 0.1)
		"loot":
			_add_number(e, "z", "Z", 120, _level_span_of() - 120, 10)
			_add_number(e, "x", "X", -C.HALF_W_PORTRAIT, C.HALF_W_PORTRAIT, 5)
			_add_number(e, "y", "Y", -C.HALF_H_PORTRAIT, C.HALF_H_PORTRAIT, 5)
			_add_option(e, "kind", "Type", EditorLevel.POWER_KINDS)
		"finish":
			_add_number(e, "z", "Position Z", 120, _level_span_of() - 120, 10)
		"magnet":
			# POSITION LIBRE sur les 3 axes + ROTATION 3 axes + taille/épaisseur du fer à cheval
			_add_number(e, "x", "Position X", -C.HALF_W_PORTRAIT, C.HALF_W_PORTRAIT, 5)
			_add_number(e, "y", "Position Y", -C.HALF_H_PORTRAIT, C.HALF_H_PORTRAIT, 5)
			_add_number(e, "z", "Position Z", 120, _level_span_of() - 120, 10)
			_add_number(e, "rx", "Rot X°", -180, 180, 5)
			_add_number(e, "ry", "Rot Y°", -180, 180, 5)
			_add_number(e, "rz", "Rot Z°", -180, 180, 5)
			_add_number(e, "size", "Taille", 0.4, 3.0, 0.1)
			_add_number(e, "thick", "Epaisseur", 10, 160, 2)
			_add_number(e, "zr", "Portée", 80, 900, 5)
			_add_number(e, "strength", "Force", 80, 1800, 10)
	# VERROU : fige l'objet contre les GESTES 3D (drag/pinch/poignées/gomme). L'inspecteur reste actif
	# → on ajuste encore aux sliders, et on déverrouille ici. Demande David : « posé, ok, verrouille ».
	var lockb := _button(("DEVERROUILLER" if bool(e.get("locked", false)) else "Verrouiller (fige les gestes)"), func():
		push_undo()
		e["locked"] = not bool(e.get("locked", false))
		_apply_pack()
		_refresh_inspector()
	)
	lockb.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_inspector.add_child(lockb)
	# ACTIONS : boutons EXTENSIBLES sans largeur fixe → la rangée ne peut JAMAIS élargir le panneau.
	var dup_row := HBoxContainer.new()
	dup_row.add_theme_constant_override("separation", 4)
	for pair in [["Dupliquer", duplicate_selection], ["Copier", copy_selection], ["Coller", paste_into_current], ["Motif", save_selection_as_motif]]:
		var db := _button(String(pair[0]), pair[1])
		db.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		db.add_theme_font_size_override("font_size", int(12 * _s))
		db.clip_text = true
		dup_row.add_child(db)
	_inspector.add_child(dup_row)
	var rep_row := HBoxContainer.new()
	rep_row.add_theme_constant_override("separation", 4)
	rep_row.add_child(_label("Répéter en Z"))
	for pr in [[3, "×3"], [5, "×5"]]:
		var rn: int = pr[0]
		var rb := _button(String(pr[1]), func(): repeat_selection(rn))
		rb.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		rb.add_theme_font_size_override("font_size", int(12 * _s))
		rep_row.add_child(rb)
	_inspector.add_child(rep_row)
	_inspector.add_child(_button("Supprimer", _delete_selected, 200))

func _refresh_theme() -> void:
	if _theme_box == null:
		return
	for c in _theme_box.get_children():
		c.queue_free()
	var lvl := _current_level()
	_theme_box.add_child(_label("Thème niveau %d" % (_level + 1)))
	# COULEUR DU COULOIR au NUANCIER tactile (fini le picker popup) : une case écrit hue/sat du thème.
	var th: Dictionary = lvl["theme"]
	var prow := HBoxContainer.new()
	prow.add_theme_constant_override("separation", 6)
	prow.add_child(_label("Couleur du couloir"))
	var pv := Panel.new()
	pv.custom_minimum_size = Vector2(44 * _s, 30 * _s)
	var pst := StyleBoxFlat.new()
	pst.bg_color = Color.from_hsv(float(th["hue"]), float(th["sat"]), 0.95)
	pst.set_corner_radius_all(7)
	pv.add_theme_stylebox_override("panel", pst)
	prow.add_child(pv)
	_theme_box.add_child(prow)
	var tgrid := GridContainer.new()
	tgrid.columns = 6
	tgrid.add_theme_constant_override("h_separation", 4)
	tgrid.add_theme_constant_override("v_separation", 4)
	var cur_hex := Color.from_hsv(float(th["hue"]), float(th["sat"]), 0.95).to_html(false)
	for hex in PALETTE:
		var sw := Button.new()
		sw.focus_mode = Control.FOCUS_NONE
		sw.custom_minimum_size = Vector2(30 * _s, 30 * _s)
		var st := StyleBoxFlat.new()
		st.bg_color = Color.html(hex)
		st.set_corner_radius_all(7)
		if String(hex) == cur_hex:
			st.border_width_bottom = 3; st.border_width_top = 3; st.border_width_left = 3; st.border_width_right = 3
			st.border_color = Color(1, 1, 1, 0.95)
		var hx := String(hex)
		sw.add_theme_stylebox_override("normal", st)
		sw.add_theme_stylebox_override("hover", st)
		sw.add_theme_stylebox_override("pressed", st)
		sw.pressed.connect(func():
			push_undo()
			var c := Color.html(hx)
			th["hue"] = c.h
			th["sat"] = clampf(c.s, 0.15, 0.95)
			_apply_pack()
			_refresh_theme()
		)
		tgrid.add_child(sw)
	_theme_box.add_child(tgrid)
	_add_number(lvl["theme"], "valK", "Lumière", 0.08, 1.0, 0.01, _theme_box)
	_add_bool(lvl["theme"], "rainbow", "Arc-en-ciel (cycle depuis ta couleur)", _theme_box)
	_add_option(lvl["theme"], "floor", "Sol", EditorLevel.FLOORS, _theme_box)
	_add_option(lvl["theme"], "light", "Light", EditorLevel.LIGHTS, _theme_box)
	# LONGUEUR DU NIVEAU : réglable PAR NIVEAU — le couloir de ce niveau devient plus court ou plus long.
	_add_number(lvl, "span", "Longueur du niveau", 4800, 43200, 1200, _theme_box)

func _add_color_row(theme: Dictionary, parent: VBoxContainer) -> void:
	var row := HBoxContainer.new()
	row.add_child(_label("Couleur"))
	var cp := ColorPickerButton.new()
	cp.custom_minimum_size = Vector2(52, 38)
	cp.color = Color.from_hsv(float(theme["hue"]), float(theme["sat"]), 1.0)
	cp.color_changed.connect(func(c: Color):
		theme["hue"] = c.h
		theme["sat"] = c.s
		_apply_pack()
	)
	row.add_child(cp)
	parent.add_child(row)
	_add_number(theme, "valK", "Lumière", 0.08, 1.0, 0.01, parent)

## Champ numérique COMPACT : label · curseur · valeur sur UNE seule ligne (perfect-fit iPad, pas d'ascenseur).
func _add_number(dict: Dictionary, key: String, label: String, minv: float, maxv: float, step: float, parent: VBoxContainer = null) -> void:
	var box := _inspector if parent == null else parent
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 8)
	row.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var name := Label.new()
	name.text = label
	name.custom_minimum_size = Vector2(90 * _s, 0)
	name.clip_text = true
	name.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	name.add_theme_font_size_override("font_size", int(12 * _s))
	row.add_child(name)
	var s := HSlider.new()
	s.min_value = minv
	s.max_value = maxv
	s.step = step
	s.value = clampf(float(dict.get(key, minv)), minv, maxv)
	s.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	s.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	s.custom_minimum_size = Vector2(0, 30 * _s)
	var value_label := Label.new()
	value_label.custom_minimum_size = Vector2(52 * _s, 0)
	value_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	value_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	value_label.add_theme_font_size_override("font_size", int(12 * _s))
	value_label.add_theme_color_override("font_color", Color(1.0, 0.86, 0.42))
	value_label.text = _num_text(s.value, step)
	s.value_changed.connect(func(v: float):
		push_undo_coalesced()
		var nv = _snap_number(v, step)
		dict[key] = nv
		value_label.text = _num_text(float(nv), step)
		_apply_pack()
	)
	row.add_child(s)
	row.add_child(value_label)
	box.add_child(row)

func _snap_number(v: float, step: float):
	var snapped: float = v
	if step > 0.0:
		snapped = round(v / step) * step
	if step >= 1.0:
		return int(round(snapped))
	return snapped

func _num_text(v: float, step: float) -> String:
	if step >= 1.0:
		return str(int(round(v)))
	if step >= 0.1:
		return "%.1f" % v
	return "%.2f" % v

func _add_bool(dict: Dictionary, key: String, label: String, parent: VBoxContainer = null) -> void:
	var box := _inspector if parent == null else parent
	var cb := CheckBox.new()
	cb.text = label
	cb.button_pressed = bool(dict.get(key, false))
	cb.toggled.connect(func(v: bool):
		push_undo()
		dict[key] = v
		_apply_pack()
	)
	box.add_child(cb)

func _add_option(dict: Dictionary, key: String, label: String, opts: Array, parent: VBoxContainer = null) -> void:
	var box := _inspector if parent == null else parent
	var row := HBoxContainer.new()
	row.add_child(_label(label))
	var ob := OptionButton.new()
	ob.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	for o in opts:
		ob.add_item(String(o))
	var idx := maxi(0, opts.find(dict.get(key, opts[0] if opts.size() > 0 else "")))
	ob.select(idx)
	ob.item_selected.connect(func(i: int):
		push_undo()
		dict[key] = ob.get_item_text(i)
		_apply_pack()
	)
	row.add_child(ob)
	box.add_child(row)

## COULEUR PERSO d'un obstacle : case « Perso » (sinon couleur du décor) + pastille ColorPicker.
## Stockée en hex "rrggbb" ; "" = pas d'override (le rendu reprend la teinte du décor).
## COULEUR tactile : aperçu + « Auto » (couleur du décor) + « Pipette » (prendre la couleur d'un autre
## élément au tap) + NUANCIER 24 cases (gros carrés doigt). Zéro popup desktop.
func _add_color(dict: Dictionary, key: String, label: String, parent: VBoxContainer = null) -> void:
	var box := _inspector if parent == null else parent
	var cur := String(dict.get(key, ""))
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 5)
	var clab := Label.new()
	clab.text = label
	clab.add_theme_font_size_override("font_size", int(12 * _s))
	row.add_child(clab)
	var preview := Panel.new()   # aperçu de la couleur courante
	preview.custom_minimum_size = Vector2(36 * _s, 28 * _s)
	var pst := StyleBoxFlat.new()
	pst.bg_color = Color.html(cur) if cur != "" else Color(0.25, 0.28, 0.36)
	pst.set_corner_radius_all(7)
	pst.border_width_bottom = 2; pst.border_width_top = 2; pst.border_width_left = 2; pst.border_width_right = 2
	pst.border_color = Color(1, 1, 1, 0.35)
	preview.add_theme_stylebox_override("panel", pst)
	row.add_child(preview)
	if cur == "":
		var auto_lbl := Label.new()
		auto_lbl.text = "auto"
		auto_lbl.add_theme_font_size_override("font_size", int(11 * _s))
		auto_lbl.add_theme_color_override("font_color", Color(0.7, 0.78, 0.9, 0.8))
		row.add_child(auto_lbl)
	box.add_child(row)
	# RÉCENTS : les 6 dernières couleurs utilisées (partagées par tout le pack — cohérence de campagne)
	_ensure_recents()
	if (pack["recent_colors"] as Array).size() > 0:
		var rrow := HBoxContainer.new()
		rrow.add_theme_constant_override("separation", 4)
		var rl := Label.new()
		rl.text = "récents"
		rl.add_theme_font_size_override("font_size", int(10 * _s))
		rl.add_theme_color_override("font_color", Color(0.65, 0.72, 0.85, 0.8))
		rrow.add_child(rl)
		for rhex in pack["recent_colors"]:
			rrow.add_child(_swatch_btn(dict, key, String(rhex), cur))
		box.add_child(rrow)
	# NUANCIER : 24 cases en grille 6 colonnes × 4 rangées (calibré pour la largeur du panneau)
	var grid := GridContainer.new()
	grid.columns = 6
	grid.add_theme_constant_override("h_separation", 4)
	grid.add_theme_constant_override("v_separation", 4)
	for hex in PALETTE:
		grid.add_child(_swatch_btn(dict, key, String(hex), cur))
	box.add_child(grid)
	# ACTIONS couleur sur LEUR ligne (3 boutons extensibles = jamais tronqué, quel que soit l'écran)
	var act := HBoxContainer.new()
	act.add_theme_constant_override("separation", 5)
	var autoB := _button("Auto", func():
		push_undo()
		dict[key] = ""
		_apply_pack()
		_refresh_inspector()
	)
	var pipB := _button("Pipette", func():
		_pipetteKey = key
		if _status != null:
			_status.text = "PIPETTE : tape un élément dans la vue pour prendre sa couleur"
	)
	var allB := _button("A tous", func(): apply_color_to_similar(key))
	for ab in [autoB, pipB, allB]:
		ab.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		ab.add_theme_font_size_override("font_size", int(13 * _s))
		act.add_child(ab)
	box.add_child(act)

## Case de couleur tactile avec PREVIEW A/B : maintien = essai LIVE (sans undo) ; relâcher sur la case
## = commit (undo + récents) ; glisser hors de la case = annule (retour à l'ancienne couleur).
func _swatch_btn(dict: Dictionary, key: String, hx: String, cur: String) -> Button:
	var sw := Button.new()
	sw.focus_mode = Control.FOCUS_NONE
	sw.custom_minimum_size = Vector2(30 * _s, 30 * _s)
	var st := StyleBoxFlat.new()
	st.bg_color = Color.html(hx)
	st.set_corner_radius_all(7)
	if hx == cur:
		st.border_width_bottom = 3; st.border_width_top = 3; st.border_width_left = 3; st.border_width_right = 3
		st.border_color = Color(1, 1, 1, 0.95)   # case sélectionnée = liseré blanc
	sw.add_theme_stylebox_override("normal", st)
	sw.add_theme_stylebox_override("hover", st)
	sw.add_theme_stylebox_override("pressed", st)
	sw.button_down.connect(func():
		_abDict = dict; _abKey = key; _abOld = String(dict.get(key, "")); _abCommitted = false
		dict[key] = hx        # ESSAI live immédiat (rendu seul — l'undo n'arrive qu'au commit)
		_apply_pack()
	)
	sw.pressed.connect(func():
		if _abDict.is_empty():
			return
		_abCommitted = true
		dict[key] = _abOld    # revient à l'ancien, puis commit PROPRE (snapshot d'undo correct)
		push_undo()
		dict[key] = hx
		_push_recent(hx)
		_abDict = {}
		_apply_pack()
		_refresh_inspector()
	)
	sw.button_up.connect(func():
		call_deferred("_ab_maybe_cancel")   # button_up part AVANT pressed → on tranche à la frame suivante
	)
	return sw

## Fin d'un essai A/B : si aucun commit n'a eu lieu (relâché HORS de la case), retour à l'ancienne couleur.
func _ab_maybe_cancel() -> void:
	if _abDict.is_empty():
		_abCommitted = false
		return
	if _abCommitted:
		_abCommitted = false
		return
	_abDict[_abKey] = _abOld
	_abDict = {}
	_apply_pack()

func _ensure_recents() -> void:
	if not pack.has("recent_colors") or typeof(pack["recent_colors"]) != TYPE_ARRAY:
		pack["recent_colors"] = []

func _push_recent(hex: String) -> void:
	_ensure_recents()
	var rec: Array = pack["recent_colors"]
	rec.erase(hex)
	rec.push_front(hex)
	while rec.size() > 6:
		rec.pop_back()

## Copie la couleur (ou l'absence de couleur = auto) de la sélection vers TOUTES les entités du même
## type du niveau courant. Un seul cran d'undo.
func apply_color_to_similar(key: String) -> void:
	var e = _selected_entity()
	if e == null:
		return
	var kind := String(_selection["kind"])
	var arr := _arr_key(kind)
	if arr == "":
		return
	var hex := String(e.get(key, ""))
	push_undo()
	var n := 0
	for o in _current_level()[arr]:
		o[key] = hex
		n += 1
	_apply_pack()
	_refresh_inspector()
	if _status != null:
		_status.text = "%d élément(s) recoloré(s)" % n if hex != "" else "%d élément(s) repassés en couleur auto" % n

# ------------------------------------------------------------------- pipette
func pipette_active() -> bool:
	return _pipetteKey != ""

## Couleur EFFECTIVE d'un élément (pour la pipette) : sa couleur perso, sinon sa couleur signature
## (loot par type, aimant violet), sinon la teinte du THÈME de son niveau.
func element_color_of(li: int, kind: String, id: String) -> String:
	if li < 0 or li >= pack["levels"].size():
		return ""
	var lvl: Dictionary = pack["levels"][li]
	var arr := _arr_key(kind)
	if arr == "":
		return ""
	for e in lvl[arr]:
		if String(e["id"]) == id:
			var own := String(e.get("color", ""))
			if own != "":
				return own
			match kind:
				"loot":
					match String(e.get("kind", "")):
						"life": return "4dff66"
						"bigger", "twin": return "66e5ff"
						"glue": return "e5cc4d"
						"slow": return "80b3ff"
						"multi": return "99ffb3"
						"pierce": return "ff99ff"
						"shield": return "b3e5ff"
						"x2": return "ffe54d"
						"fast": return "ff6650"
						"fog": return "998099"
					return "80ff99"
				"magnet":
					return "9980ff"
			var th: Dictionary = lvl.get("theme", {})
			return Color.from_hsv(float(th.get("hue", 0.58)), float(th.get("sat", 0.72)), 0.95).to_html(false)
	return ""

## Le tap pipette a touché un élément : applique SA couleur à la sélection courante, désarme.
func pipette_pick(li: int, kind: String, id: String) -> void:
	var key := _pipetteKey
	_pipetteKey = ""
	var hex := element_color_of(li, kind, id)
	var e = _selected_entity()
	if e == null or hex == "":
		if _status != null:
			_status.text = "Pipette : rien à prélever ici"
		return
	push_undo()
	e[key] = hex
	_apply_pack()
	_refresh_inspector()
	if _status != null:
		_status.text = "Couleur prélevée"

func pipette_cancel() -> void:
	_pipetteKey = ""
	if _status != null:
		_status.text = "Pipette annulée (tape un élément la prochaine fois)"

# ------------------------------------------------------------------- opérations données
func _selected_entity():
	var lvl := _current_level()
	var arr := {"gate": "gates", "obstacle": "obstacles", "loot": "powerups", "magnet": "magnets"}.get(_selection["kind"], "")
	if arr == "":
		return null
	for e in lvl[arr]:
		if e["id"] == _selection["id"]:
			return e
	return null

func _delete_selected() -> void:
	var lvl := _current_level()
	if multi_active():
		push_undo()   # 1 cran d'annulation pour toute la suppression de groupe
		for s in _multiSel:
			var sarr := _arr_key(String(s["kind"]))
			if sarr == "":
				continue
			for i in range(lvl[sarr].size() - 1, -1, -1):
				if String(lvl[sarr][i]["id"]) == String(s["id"]):
					lvl[sarr].remove_at(i)
					break
		_multiSel = []
		_selection = {"kind": "", "id": ""}
		_apply_pack()
		_refresh_all()
		return
	var arr := {"gate": "gates", "obstacle": "obstacles", "loot": "powerups", "magnet": "magnets"}.get(_selection["kind"], "")
	if arr == "":
		return
	push_undo()
	for i in range(lvl[arr].size() - 1, -1, -1):
		if lvl[arr][i]["id"] == _selection["id"]:
			lvl[arr].remove_at(i)
			break
	_selection = {"kind": "", "id": ""}
	_apply_pack()
	_refresh_all()

# --- COPIER / COLLER / DUPLIQUER un élément (presse-papier persistant entre niveaux) ---
func _arr_key(kind: String) -> String:
	return {"gate": "gates", "obstacle": "obstacles", "loot": "powerups", "magnet": "magnets", "finish": "finishes"}.get(kind, "")

func _fresh_id(kind: String) -> String:
	_seq += 1
	return "%s_%d_%d" % [kind, Time.get_ticks_msec() % 100000, _seq]

func copy_selection() -> void:
	var e = _selected_entity()
	if e == null:
		return
	_clip = {"kind": String(_selection["kind"]), "entity": (e as Dictionary).duplicate(true)}
	if _status != null:
		_status.text = "Copié — colle avec « Coller »"

func paste_into_current() -> void:
	if _clip.is_empty():
		return
	var kind := String(_clip["kind"])
	var arr := _arr_key(kind)
	if arr == "":
		return
	var lvl := _current_level()
	var e: Dictionary = (_clip["entity"] as Dictionary).duplicate(true)
	e["id"] = _fresh_id(kind)
	# décale le clone pour ne pas recouvrir l'original
	if kind == "gate":
		e["z"] = clampf(float(e.get("z", 1000.0)) + 320.0, 120.0, _level_span_of() - 120.0)   # >160 (règle anti mur-sur-mur)
	else:
		var cell := 2.0 * float(C.HALF_W_PORTRAIT) / float(C.EDITOR_GCOLS)
		e["x"] = clampf(float(e.get("x", 0.0)) + cell, -float(C.HALF_W_PORTRAIT), float(C.HALF_W_PORTRAIT))
	push_undo()
	lvl[arr].append(e)
	set_selection(_level, kind, String(e["id"]))
	_apply_pack()
	_refresh_all()
	if _status != null:
		_status.text = "Collé"

func duplicate_selection() -> void:
	if multi_active():
		_duplicate_group()
		return
	copy_selection()
	paste_into_current()

## Duplique tout le GROUPE (clones décalés d'une case, ids frais) → le clone devient la sélection.
func _duplicate_group() -> void:
	var lvl := _current_level()
	var cell := 2.0 * float(C.HALF_W_PORTRAIT) / float(C.EDITOR_GCOLS)
	push_undo()
	var newSels: Array = []
	for me in _multi_entities():
		var kind := String(me["kind"])
		var arr := _arr_key(kind)
		var e: Dictionary = (me["e"] as Dictionary).duplicate(true)
		e["id"] = _fresh_id(kind)
		if kind == "gate":
			e["z"] = clampf(float(e.get("z", 1000.0)) + 320.0, 120.0, _level_span_of() - 120.0)
		else:
			e["x"] = clampf(float(e.get("x", 0.0)) + cell, -float(C.HALF_W_PORTRAIT), float(C.HALF_W_PORTRAIT))
		lvl[arr].append(e)
		newSels.append({"kind": kind, "id": String(e["id"])})
	_apply_pack()
	set_multi_selection(newSels)

# ------------------------------------------------------------------- peinture (drag-to-paint)
## Session de PEINTURE (outil Cube au glissé) : un seul push_undo pour toute la traînée de cubes.
func begin_paint() -> void:
	if _painting:
		return
	push_undo()
	_painting = true

func end_paint() -> void:
	_painting = false

## RÉPÈTE la sélection N fois EN PROFONDEUR (escalier/tunnel de motifs en 2 taps). Les clones forment
## le nouveau groupe. Espacement : un pas de grille Z (300) pour les objets, 320 pour les murs.
func repeat_selection(n: int) -> void:
	var ents := _multi_entities() if multi_active() else ([{"kind": String(_selection["kind"]), "e": _selected_entity()}] if _selected_entity() != null else [])
	if ents.is_empty():
		return
	var lvl := _current_level()
	push_undo()
	var newSels: Array = []
	for i in range(1, n + 1):
		for me in ents:
			var kind := String(me["kind"])
			var arr := _arr_key(kind)
			if arr == "":
				continue
			var step := 320.0 if kind == "gate" else 300.0
			var e: Dictionary = (me["e"] as Dictionary).duplicate(true)
			e["id"] = _fresh_id(kind)
			e["z"] = clampf(float(e["z"]) + step * float(i), 120.0, _level_span_of() - 120.0)
			if kind == "gate":
				var clash := false
				for eg in lvl["gates"]:
					if absf(float(eg["z"]) - float(e["z"])) < 160.0:
						clash = true
						break
				if clash:
					continue
			lvl[arr].append(e)
			newSels.append({"kind": kind, "id": String(e["id"])})
	_apply_pack()
	if newSels.size() > 0:
		set_multi_selection(newSels)
	if _status != null:
		_status.text = "Répété ×%d (%d éléments créés)" % [n, newSels.size()]

## GOMME : efface un élément (cube/loot/aimant) sous le doigt. La session de gommage (press+drag)
## = UN SEUL cran d'undo (réutilise le mécanisme de peinture). Les murs se suppriment via l'inspecteur.
func erase_element(li: int, kind: String, id: String) -> void:
	var arr := _arr_key(kind)
	if arr == "" or kind == "gate":
		return
	# VERROU : un élément verrouillé ne se gomme pas (protection anti-doigt)
	var lvl0: Dictionary = pack["levels"][clampi(li, 0, pack["levels"].size() - 1)]
	for e0 in lvl0[arr]:
		if String(e0["id"]) == id and bool(e0.get("locked", false)):
			if _status != null:
				_status.text = "Verrouillé — déverrouille-le d'abord (inspecteur)"
			return
	if not _painting:
		push_undo()
		_painting = true   # end_paint() au relâcher (déjà câblé côté editor3d)
	var lvl: Dictionary = pack["levels"][clampi(li, 0, pack["levels"].size() - 1)]
	for i in range(lvl[arr].size() - 1, -1, -1):
		if String(lvl[arr][i]["id"]) == id:
			lvl[arr].remove_at(i)
			break
	if String(_selection["id"]) == id:
		_selection = {"kind": "", "id": ""}
	_apply_pack()

# ------------------------------------------------------------------- bibliothèque de MOTIFS
## Le pack de travail peut prédater la clé `library` (jamais réassigné) → la créer au besoin.
func _ensure_library() -> void:
	if not pack.has("library") or typeof(pack["library"]) != TYPE_ARRAY:
		pack["library"] = []

## Sauve la sélection (groupe ou simple) comme MOTIF réutilisable : z relatifs au plus proche, x/y gardés.
func save_selection_as_motif() -> void:
	_ensure_library()
	var ents := _multi_entities() if multi_active() else ([{"kind": String(_selection["kind"]), "e": _selected_entity()}] if _selected_entity() != null else [])
	if ents.is_empty():
		if _status != null:
			_status.text = "Rien à sauver — sélectionne d'abord des éléments"
		return
	var minZ := 1e18
	for me in ents:
		minZ = minf(minZ, float((me["e"] as Dictionary).get("z", 0.0)))
	var items: Array = []
	for me in ents:
		var e: Dictionary = (me["e"] as Dictionary).duplicate(true)
		items.append({"kind": String(me["kind"]), "dz": float(e.get("z", 0.0)) - minZ, "e": e})
	push_undo()
	pack["library"].append({"name": "Motif %d" % (pack["library"].size() + 1), "items": items})
	_apply_pack()
	_refresh_all()
	if _status != null:
		_status.text = "Motif sauvé (%d éléments) — onglet Motifs pour l'estamper" % items.size()

## ESTAMPE un motif au CURSEUR (plan de construction) : clones à ids frais, z = curseur + dz.
func stamp_motif(idx: int) -> void:
	_ensure_library()
	if idx < 0 or idx >= pack["library"].size():
		return
	var motif: Dictionary = pack["library"][idx]
	var lvl := _current_level()
	var curZ := clampf((game.playerZ if game != null else 0.0) + 820.0 - _level_base(), 120.0, _level_span_of() - 120.0)
	push_undo()
	var newSels: Array = []
	var skipped := 0
	for it in motif["items"]:
		var kind := String(it["kind"])
		var arr := _arr_key(kind)
		if arr == "":
			continue
		var e: Dictionary = (it["e"] as Dictionary).duplicate(true)
		e["id"] = _fresh_id(kind)
		e["z"] = clampf(curZ + float(it.get("dz", 0.0)), 120.0, _level_span_of() - 120.0)
		if kind == "gate":
			var clash := false   # anti mur-sur-mur
			for eg in lvl["gates"]:
				if absf(float(eg["z"]) - float(e["z"])) < 160.0:
					clash = true
					break
			if clash:
				skipped += 1
				continue
		lvl[arr].append(e)
		newSels.append({"kind": kind, "id": String(e["id"])})
	_apply_pack()
	set_multi_selection(newSels)
	_menuOpen = false
	if _menuPanel != null:
		_menuPanel.visible = false
	_update_inspector_visible()
	if _status != null:
		_status.text = "Motif estampé (%d éléments%s)" % [newSels.size(), ", %d mur(s) ignoré(s) : trop proche d'un mur existant" % skipped if skipped > 0 else ""]

func delete_motif(idx: int) -> void:
	_ensure_library()
	if idx < 0 or idx >= pack["library"].size():
		return
	push_undo()
	pack["library"].remove_at(idx)
	_apply_pack()
	_refresh_all()

func _select_level(i: int) -> void:
	_level = clampi(i, 0, pack["levels"].size() - 1)
	_selection = {"kind": "", "id": ""}
	_refresh_all()

## Vide le niveau courant (murs/cubes/loots/aimants) — toile vierge. Annulable.
## « Vider » est destructeur → 2 taps : le 1er arme (le bouton l'affiche), le 2e dans les 3 s exécute.
func _clear_level_pressed() -> void:
	var now := Time.get_ticks_msec()
	if _clearArmedMs != 0 and now - _clearArmedMs <= 3000:
		_clearArmedMs = 0
		if _clearBtn != null:
			_clearBtn.text = "Vider"
		_clear_level()
	else:
		_clearArmedMs = now
		if _clearBtn != null:
			_clearBtn.text = "Confirmer ?"
		if _status != null:
			_status.text = "Vider le niveau ? Re-tape pour confirmer (Undo possible après)"

func _clear_level() -> void:
	push_undo()
	var lvl := _current_level()
	lvl["gates"] = []
	lvl["obstacles"] = []
	lvl["powerups"] = []
	lvl["magnets"] = []
	_selection = {"kind": "", "id": ""}
	_holeSel = -1
	_apply_pack()
	_refresh_all()
	if _status != null:
		_status.text = "Niveau vidé"

## Saute au niveau i : curseur à son entrée, sélection nettoyée (pager < > de la barre du bas).
func goto_level_index(i: int) -> void:
	var ni := clampi(i, 0, pack["levels"].size() - 1)
	if ni == _level:
		return
	_level = ni
	_selection = {"kind": "", "id": ""}
	_multiSel = []
	_holeSel = -1
	if game != null:
		game.playerZ = _level_base()
	_refresh_all()

## PANNEAU OUVERTURE (objet à part entière) : réglages de L'OUVERTURE + navigation + SON bouton
## Supprimer (toujours visible, ne touche jamais le mur). « Retour au mur » = panneau du mur.
func _build_hole_inspector(gate: Dictionary) -> void:
	var holes: Array = gate["holes"]
	var h: Dictionary = holes[_holeSel]
	_inspector.add_child(_label("OUVERTURE %d / %d" % [_holeSel + 1, holes.size()]))
	var sub := _label("du mur %s" % String(gate["id"]))
	sub.add_theme_font_size_override("font_size", int(10 * _s))
	sub.add_theme_color_override("font_color", Color(0.65, 0.72, 0.85, 0.8))
	_inspector.add_child(sub)
	# navigation : retour mur + autres ouvertures
	var nav := HBoxContainer.new()
	nav.add_theme_constant_override("separation", 4)
	var back := _button("< Mur", func(): set_hole_sel(-1))
	back.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	nav.add_child(back)
	for i in range(holes.size()):
		var idx := i
		var hb := _button("O%d" % (i + 1), func(): set_hole_sel(idx), 46)
		hb.toggle_mode = true
		hb.button_pressed = (i == _holeSel)
		nav.add_child(hb)
	_inspector.add_child(nav)
	_add_number(h, "x", "X", -C.HALF_W_PORTRAIT, C.HALF_W_PORTRAIT, 5)
	_add_number(h, "y", "Y", -C.HALF_H_PORTRAIT, C.HALF_H_PORTRAIT, 5)
	_add_number(h, "w", "Largeur", 60, C.HALF_W_PORTRAIT * 2, 5)
	_add_number(h, "h", "Hauteur", 60, C.HALF_H_PORTRAIT * 2, 5)
	# MODE (avec REFRESH : les réglages affichés dépendent du mode choisi)
	var mrow := HBoxContainer.new()
	mrow.add_child(_label("Mode"))
	var mob := OptionButton.new()
	mob.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	for mo in EditorLevel.GATE_MODES:
		mob.add_item(String(mo))
	mob.select(maxi(0, EditorLevel.GATE_MODES.find(String(h.get("mode", "fixed")))))
	mob.item_selected.connect(func(i: int):
		push_undo()
		h["mode"] = mob.get_item_text(i)
		_apply_pack()
		_refresh_inspector()
	)
	mrow.add_child(mob)
	_inspector.add_child(mrow)
	_add_option(h, "shape", "Forme (rect/rond/triangle)", EditorLevel.HOLE_SHAPES)
	_add_number(h, "rot", "Rotation°", -180, 180, 5)
	match String(h.get("mode", "fixed")):
		"porte":
			# PORTE cyclique : sens de fermeture, temps ouvert/fermé, vitesse de transition, décalage.
			_add_option(h, "axis", "Sens (x=latéral y=vertical)", EditorLevel.GATE_AXES)
			_add_number(h, "open_t", "Reste OUVERT (s)", 0.2, 20, 0.1)
			_add_number(h, "close_t", "Reste FERMÉ (s)", 0.2, 20, 0.1)
			_add_number(h, "trans_t", "Fermeture en (s)", 0.1, 4, 0.05)
			_add_number(h, "phase", "Décalage (s)", 0, 20, 0.1)
		"slider":
			_add_option(h, "axis", "Axe", EditorLevel.GATE_AXES)
			_add_number(h, "period", "Période (s)", 0.4, 12, 0.1)
			_add_number(h, "amp", "Amplitude", 0, 800, 5)
			_add_number(h, "phase", "Décalage", 0, 12, 0.1)
		"elevator":
			_add_option(h, "axis", "Axe", EditorLevel.GATE_AXES)
			_add_number(h, "period", "Période (s)", 0.4, 12, 0.1)
			_add_number(h, "phase", "Décalage", 0, 12, 0.1)
		"grow":
			_add_number(h, "period", "Période (s)", 0.4, 12, 0.1)
			_add_number(h, "phase", "Décalage", 0, 12, 0.1)
	# SUPPRIMER L'OUVERTURE : TOUJOURS visible ici — ne supprime QUE l'ouverture (jamais le mur).
	_inspector.add_child(_button("Supprimer L'OUVERTURE", gate_delete_hole, 200))

## Marque le niveau courant VALIDÉ (choix manuel de l'auteur ; toute édition le repasse en brouillon).
func _validate_level() -> void:
	push_undo()   # (repasse en brouillon, puis on valide → l'undo restaure l'ancien statut)
	_current_level()["status"] = "valide"
	_apply_pack()
	_refresh_all()
	if _status != null:
		_status.text = "Niveau marqué VALIDÉ"

func _goto_level() -> void:
	# place le curseur de construction à l'entrée du niveau sélectionné
	if game != null:
		game.playerZ = _level_base()
	_menuOpen = false
	if _menuPanel != null:
		_menuPanel.visible = false
	_update_inspector_visible()

func _add_level() -> void:
	push_undo()
	pack["levels"].append(EditorLevel.default_level(pack["levels"].size()))
	_level = pack["levels"].size() - 1
	_selection = {"kind": "", "id": ""}
	if game != null:
		game.playerZ = _level_base()
	_apply_pack()
	_refresh_all()

func _duplicate_level() -> void:
	push_undo()
	pack["levels"].insert(_level + 1, EditorLevel.duplicate_level(_current_level(), _level + 1))
	_level += 1
	_selection = {"kind": "", "id": ""}
	_apply_pack()
	_refresh_all()

func _delete_level() -> void:
	if pack["levels"].size() <= 1:
		if _status != null: _status.text = "Dernier niveau : suppression impossible"
		return
	push_undo()
	pack["levels"].remove_at(_level)
	_level = clampi(_level, 0, pack["levels"].size() - 1)
	_selection = {"kind": "", "id": ""}
	_apply_pack()
	_refresh_all()

func _move_level(delta: int) -> void:
	var next := clampi(_level + delta, 0, pack["levels"].size() - 1)
	if next == _level:
		return
	push_undo()
	var lvl = pack["levels"][_level]
	pack["levels"].remove_at(_level)
	pack["levels"].insert(next, lvl)
	_level = next
	_selection = {"kind": "", "id": ""}
	_apply_pack()
	_refresh_all()

## Lance un TEST. from_here=false : depuis le début du niveau. from_here=true (appui long sur ▶) :
## depuis le curseur, VIES INFINIES (on itère une section, on ne farme pas le game-over).
## Le contexte complet (caméra/outil/sélection) est sauvé → resume_from_test le restaure à l'identique.
func _test_level(from_here := false) -> void:
	_apply_pack()
	if game == null:
		_set_active(false)
		return
	var startZ := _level_base()
	if from_here:
		startZ = maxf(startZ, game.playerZ)
	_testCtx = {"z": game.playerZ, "tool": _tool, "sel": _selection.duplicate(), "hole": _holeSel, "level": _level, "from_here": from_here, "startZ": startZ}
	test_mode = true
	test_loses = 0
	ghost = []
	ghost_losses = []   # nouveau run = nouveau fantôme (main3d enregistre la trace de la balle)
	game.start_game(1, startZ)
	game.infiniteLives = from_here
	game.status = "ready"
	_set_active(false)

## Le run de test doit-il se terminer tout seul ? (surveillé chaque frame par main3d)
## Section (« d'ici ») : terminé quand on a franchi ~2500 après le départ. Niveau : fin de partie.
func test_should_end() -> bool:
	if not test_mode or game == null:
		return false
	if String(game.status) in ["gameover", "win", "title"]:
		return true
	if bool(_testCtx.get("from_here", false)) and game.playerZ > float(_testCtx.get("startZ", 0.0)) + 2500.0:
		return true
	return false

## Fin du run de test (fin de partie, section franchie, ou tap EDITOR) : rouvre l'éditeur EXACTEMENT
## là où on travaillait — caméra, outil, sélection, niveau. completed=true marque le niveau « testé ».
func resume_from_test(completed := false) -> void:
	if not test_mode:
		return
	test_mode = false
	if game != null:
		game.infiniteLives = false
	var ctx: Dictionary = _testCtx
	_testCtx = {}
	_set_active(true)
	if not ctx.is_empty():
		_level = clampi(int(ctx.get("level", _level)), 0, pack["levels"].size() - 1)
		_tool = String(ctx.get("tool", "select"))
		_selection = ctx.get("sel", {"kind": "", "id": ""})
		_holeSel = int(ctx.get("hole", -1))
		if _selected_entity() == null:
			_selection = {"kind": "", "id": ""}
			_holeSel = -1
		if game != null:
			game.playerZ = clampf(float(ctx.get("z", game.playerZ)), 0.0, game.editor_span())
	if completed:
		var lvl := _current_level()
		if String(lvl.get("status", "brouillon")) == "brouillon":
			lvl["status"] = "teste"   # un test terminé = niveau « testé » (validé reste un choix manuel)
		# TEMPS AUTEUR : un test COMPLET du niveau (pas une section) calibre le temps cible des médailles.
		if not bool(ctx.get("from_here", true)) and game != null and game.time > 1.0:
			lvl["author_time"] = snappedf(game.time, 0.1)
	_refresh_all()
	if _status != null:
		if completed:
			_status.text = "Test : PASSÉ, aucune perte" if test_loses == 0 else "Test : passé avec %d perte(s) de balle" % test_loses
		else:
			_status.text = "Retour éditeur — replacé où tu étais"

func _quit_run() -> void:
	quit_requested.emit()
	_set_active(false)

func _apply_pack() -> void:
	# NE PAS réassigner `pack` (normalize_pack crée une COPIE → orphelinerait les widgets de l'inspecteur
	# qui référencent les entités, et les éditions suivantes seraient perdues). La normalisation se fait
	# en interne dans game.set_editor_pack (copie dédiée au moteur) ; le pack de travail garde son identité.
	if game != null:
		game.set_editor_pack(pack)
		game.editor_rebuild()
	_recompute_lint()
	# OUTILS À MÉMOIRE : mémorise les réglages de l'entité en cours d'édition (re-poser = même config)
	var _me0 = _selected_entity()
	if _me0 != null and typeof(_me0) == TYPE_DICTIONARY:
		var _me: Dictionary = _me0
		var _tk: String = {"obstacle": "cube", "loot": "loot", "gate": "gate", "magnet": "magnet"}.get(String(_selection["kind"]), "")
		if _tk != "" and _MEMO_KEYS.has(_tk):
			var memo := {}
			for kk in _MEMO_KEYS[_tk]:
				if _me.has(kk):
					memo[kk] = _me[kk]
			_lastDefaults[_tk] = memo
	_dirty = true   # AUTOSAVE : toute mutation finit sur disque (throttle dans _process)
	pack_changed.emit(pack)

## AUTOSAVE + désarmement du bouton « Vider ». Tourne aussi éditeur fermé → le flush arrive toujours.
func _process(_delta: float) -> void:
	var now := Time.get_ticks_msec()
	if _dirty and now - _lastSaveMs > 2000:
		_write_save()
	if _clearArmedMs != 0 and now - _clearArmedMs > 3000:
		_clearArmedMs = 0
		if _clearBtn != null:
			_clearBtn.text = "Vider"

## Filet : app mise en fond / tuée (iOS ou desktop) → écriture immédiate du travail en cours.
func _notification(what: int) -> void:
	if what == NOTIFICATION_APPLICATION_PAUSED or what == NOTIFICATION_WM_CLOSE_REQUEST or what == NOTIFICATION_APPLICATION_FOCUS_OUT:
		if _dirty:
			_write_save()

## LINT DE PASSABILITÉ : un mur dont AUCUNE ouverture n'admet la balle (rayon inclus, à t=0) est signalé
## en continu (rouge dans la vue + badge outliner) → plus d'aller-retour de test pour découvrir un trou
## trop petit. Source de vérité = Level.gate_openings sur les murs CŒUR (même calcul que la collision).
func _recompute_lint() -> void:
	_lintBad.clear()
	if game == null:
		return
	var lvl := _current_level()
	var base := _level_base()
	var dims := {"HALF_W": float(C.HALF_W), "HALF_H": float(C.HALF_H)}
	for eg in lvl["gates"]:
		if String(eg.get("id", "")) == "":
			continue
		var zabs := base + float(eg["z"])
		for cg in game.gates:
			if absf(float(cg["z"]) - zabs) < 1.0:
				if cg.get("kind") == "multi":
					break   # multi : les cases s'ouvrent en cycle → toujours franchissable
				# ÉCHANTILLONNE plusieurs instants : une PORTE cyclique fermée à t=0 n'est pas « infranchissable ».
				var passable := false
				for ts in [0.0, 0.8, 1.7, 2.9, 4.3]:
					for op in Level.gate_openings(cg, float(ts), dims):
						# CENTRE DE PASSAGE de la forme (centroïde du triangle) + même test que la collision
						var pc: Vector2 = Level.opening_pass_center(op)
						if Level.opening_admits(op, pc.x, pc.y, C.BALL_R + 2.0):
							passable = true
							break
					if passable:
						break
				if not passable:
					_lintBad[String(eg["id"])] = zabs
				break

func _save_pack() -> void:
	_apply_pack()
	_write_save()
	if _status != null:
		_status.text = "Sauvegardé : %d niveaux" % pack["levels"].size()

## Écriture disque silencieuse (utilisée par la sauvegarde manuelle ET l'AUTOSAVE).
func _write_save() -> void:
	var f := FileAccess.open(save_path, FileAccess.WRITE)
	if f != null:
		f.store_string(JSON.stringify(EditorLevel.normalize_pack(pack), "\t"))   # normalise une COPIE pour le fichier
		_dirty = false
		_lastSaveMs = Time.get_ticks_msec()

func _load_pack() -> void:
	if not FileAccess.file_exists(save_path):
		pack = EditorLevel.default_pack(slot_min_levels)
		pack["title"] = slot_title
		_dirty = false
		return
	var f := FileAccess.open(save_path, FileAccess.READ)
	if f == null:
		pack = EditorLevel.default_pack(slot_min_levels)
		pack["title"] = slot_title
		_dirty = false
		return
	var raw = JSON.parse_string(f.get_as_text())
	if typeof(raw) != TYPE_DICTIONARY:
		# SAVE ILLISIBLE : on ne l'écrase JAMAIS par un pack vide — copie de secours + alerte.
		var bak := FileAccess.open(save_path + ".bak", FileAccess.WRITE)
		if bak != null:
			f.seek(0)
			bak.store_string(f.get_as_text())
		pack = EditorLevel.default_pack(slot_min_levels)
		pack["title"] = slot_title
		_dirty = false
		if _status != null:
			_status.text = "SAVE ILLISIBLE — copie gardée dans ricochey_levels.json.bak"
		return
	pack = EditorLevel.normalize_pack(raw)
	while pack["levels"].size() < slot_min_levels:
		pack["levels"].append(EditorLevel.default_level(pack["levels"].size()))
	pack["title"] = slot_title
	_dirty = false

func _export_json() -> void:
	if _json != null:
		_json.text = JSON.stringify(EditorLevel.normalize_pack(pack), "\t")

func _import_json() -> void:
	var parsed = JSON.parse_string(_json.text)
	if typeof(parsed) == TYPE_DICTIONARY:
		pack = EditorLevel.normalize_pack(parsed)
		_level = 0
		_selection = {"kind": "", "id": ""}
		_holeSel = -1
		_apply_pack()
		_refresh_all()
		if _status != null:
			_status.text = "JSON importé"

const SHARE_BASE_DEFAULT := "https://brisca.estrasse.fr/ricochey"

func _share_base() -> String:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--share-base="):
			return String(a).substr(13)
	return SHARE_BASE_DEFAULT

func _mk_http() -> HTTPRequest:
	var req := HTTPRequest.new()
	req.timeout = 12.0
	add_child(req)
	return req

## PARTAGER : envoie le pack (normalisé) au serveur → code court affiché + copié au presse-papiers.
func _share_pack() -> void:
	_apply_pack()
	var body := JSON.stringify(EditorLevel.normalize_pack(pack))
	if body.length() > 512 * 1024:
		if _status != null:
			_status.text = "Pack trop gros pour le partage (512 Ko max)"
		return
	var req := _mk_http()
	if _status != null:
		_status.text = "Envoi du pack..."
	req.request_completed.connect(func(_r: int, code: int, _h: PackedStringArray, rbody: PackedByteArray):
		req.queue_free()
		if code == 200:
			var resp = JSON.parse_string(rbody.get_string_from_utf8())
			if typeof(resp) == TYPE_DICTIONARY and resp.has("code"):
				var sc := String(resp["code"])
				if _shareCode != null:
					_shareCode.text = sc
				DisplayServer.clipboard_set(sc)
				if _status != null:
					_status.text = "CODE DE PARTAGE : %s (copié — donne-le a un joueur)" % sc
				return
		if _status != null:
			_status.text = "Partage impossible (serveur %d)" % code
	, CONNECT_ONE_SHOT)
	if req.request(_share_base() + "/api/levels", PackedStringArray(["Content-Type: application/json"]), HTTPClient.METHOD_POST, body) != OK:
		req.queue_free()
		if _status != null:
			_status.text = "Partage impossible (réseau)"

## IMPORTER UN CODE : récupère le pack partagé et AJOUTE ses niveaux à la suite (Undo possible).
func _import_code() -> void:
	var code := _shareCode.text.strip_edges().to_upper().replace("RCHY-", "").replace("-", "")
	if code.length() < 4:
		if _status != null:
			_status.text = "Entre un code de partage (ex: K4TZ9W)"
		return
	var req := _mk_http()
	if _status != null:
		_status.text = "Recuperation du pack %s..." % code
	req.request_completed.connect(func(_r: int, rcode: int, _h: PackedStringArray, rbody: PackedByteArray):
		req.queue_free()
		if rcode == 200:
			var parsed = JSON.parse_string(rbody.get_string_from_utf8())
			if typeof(parsed) == TYPE_DICTIONARY:
				push_undo()
				var np := EditorLevel.normalize_pack(parsed)
				var added: int = np["levels"].size()
				for l in np["levels"]:
					pack["levels"].append(l)
				pack = EditorLevel.normalize_pack(pack)   # ré-unicité des ids inter-packs
				_level = clampi(_level, 0, pack["levels"].size() - 1)
				_apply_pack()
				_refresh_all()
				if _status != null:
					_status.text = "%d niveau(x) importes A LA SUITE de ton pack (Undo possible)" % added
				return
		if _status != null:
			_status.text = "Code introuvable ou serveur injoignable (%d)" % rcode
	, CONNECT_ONE_SHOT)
	if req.request(_share_base() + "/api/levels/" + code) != OK:
		req.queue_free()
		if _status != null:
			_status.text = "Import impossible (réseau)"

func _copy_clip() -> void:
	DisplayServer.clipboard_set(JSON.stringify(EditorLevel.normalize_pack(pack)))
	if _status != null:
		_status.text = "Pack copié dans le presse-papier"

func _paste_clip() -> void:
	var parsed = JSON.parse_string(DisplayServer.clipboard_get())
	if typeof(parsed) == TYPE_DICTIONARY:
		pack = EditorLevel.normalize_pack(parsed)
		_level = 0
		_selection = {"kind": "", "id": ""}
		_holeSel = -1
		_apply_pack()
		_refresh_all()
		if _status != null:
			_status.text = "Pack importé du presse-papier"
	elif _status != null:
		_status.text = "Presse-papier : code invalide"
