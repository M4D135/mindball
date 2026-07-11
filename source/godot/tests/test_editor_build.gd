## Teste la couche PLACEMENT de l'éditeur live SANS rendu 3D : on instancie l'overlay (Control),
## on choisit un outil, on appelle place_at (coords monde déjà projetées) et on vérifie que le pack
## ET le champ du jeu (game.gates/obstacles/...) reflètent l'édition. La projection écran→monde
## (editor3d.gd) exige un viewport 3D → vérifiée visuellement par capture, pas ici.
extends SceneTree

const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")
const Game := preload("res://core/game.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const LevelEditorOverlay := preload("res://level_editor.gd")

var ok := true

func _fail(msg: String) -> void:
	ok = false
	printerr("  ❌ " + msg)

func _initialize() -> void:
	var g := Game.new()
	var ed := LevelEditorOverlay.new()
	root.add_child(ed)                       # déclenche _ready → construit le HUD
	ed.pack = EditorLevel.default_pack()     # pack déterministe (ignore une éventuelle save user://)
	ed.setup(g)
	ed.active = true

	# --- outil par défaut = Sélection (taper ne doit rien créer) ---
	if ed._tool != "select":
		_fail("outil par défaut devrait être 'select', pas '%s'" % ed._tool)

	# --- editor_rebuild : niveau par défaut VIDE (toile vierge) ---
	g.editor_rebuild()
	if g.gates.size() != 0 or g.obstacles.size() != 0:
		_fail("niveau par défaut devrait être VIDE (gates=%d obs=%d)" % [g.gates.size(), g.obstacles.size()])
	if absf(g.editor_span() - C.STAGE_SPAN) > 0.5:
		_fail("editor_span faux pour 1 niveau: %f" % g.editor_span())

	# --- place un obstacle à z_abs=2000 (niveau 0), x=100, y=-50 ---
	ed._tool = "cube"
	var n_before: int = ed.pack["levels"][0]["obstacles"].size()
	ed.place_at(2000.0, 100.0, -50.0)
	var obs: Array = ed.pack["levels"][0]["obstacles"]
	if obs.size() != n_before + 1:
		_fail("place_at obstacle: pack non muté (%d→%d)" % [n_before, obs.size()])
	var last: Dictionary = obs[obs.size() - 1]
	if absf(float(last["x"]) - 100.0) > 0.5 or absf(float(last["z"]) - 2000.0) > 0.5:
		_fail("place_at obstacle: coords fausses %s" % str(last))
	# le placement NE sélectionne PAS (dépose simple → pas d'inspecteur qui masque)
	if ed._selection["kind"] != "":
		_fail("place_at ne doit PAS auto-sélectionner (%s)" % str(ed._selection))

	# le champ du jeu doit refléter l'ajout (editor_rebuild appelé par place_at→_apply_pack)
	var found := false
	for o in g.obstacles:
		if absf(float(o["z"]) - 2000.0) < 1.0 and absf(float(o["x"]) - 100.0) < 1.0:
			found = true
	if not found:
		_fail("game.obstacles ne reflète pas l'obstacle placé")

	# --- BUG INSPECTEUR : éditions RÉPÉTÉES via la même référence d'entité doivent TOUTES s'appliquer ---
	# (cassé si _apply_pack réassignait `pack` → la 2e édition tapait dans un objet orphelin)
	last["w"] = 999.0
	ed._apply_pack()
	last["w"] = 88.0
	ed._apply_pack()
	var w_ok := false
	for o in g.obstacles:
		if absf(float(o["z"]) - 2000.0) < 1.0 and absf(float(o["w"]) - 88.0) < 0.5:
			w_ok = true
	if not w_ok:
		_fail("inspecteur: édition répétée non appliquée (largeur finale attendue = 88)")

	# --- PROFONDEUR (Z) : bouger l'objet en avant/arrière, clampé dans le niveau ---
	ed.set_selection(0, "obstacle", String(last["id"]))
	var z0 := float(last["z"])
	ed.nudge_selected_z(500.0)
	if absf(float(last["z"]) - (z0 + 500.0)) > 0.5:
		_fail("nudge_selected_z: profondeur non modifiée (%f vs %f)" % [last["z"], z0 + 500.0])
	ed.nudge_selected_z(9.0e9)   # clamp haut dans le niveau
	if float(last["z"]) > C.STAGE_SPAN - 119.0:
		_fail("nudge_selected_z: pas clampé dans le niveau (%f)" % last["z"])

	# --- place un MUR : il doit être PLEIN (0 ouverture) ; l'outil Ouverture ajoute les trous ---
	ed._tool = "gate"
	ed.place_at(2600.0, 0.0, 0.0)
	var glist: Array = ed.pack["levels"][0]["gates"]
	var gate: Dictionary = glist[glist.size() - 1]
	if gate["holes"].size() != 0:
		_fail("place_at gate: le mur doit être PLEIN (0 ouverture), a %d" % gate["holes"].size())
	# un 2e mur à la MÊME profondeur doit être REFUSÉ (pas de mur-sur-mur)
	var before_walls := glist.size()
	ed.place_at(2600.0, 0.0, 0.0)
	if ed.pack["levels"][0]["gates"].size() != before_walls:
		_fail("place_at gate: mur-sur-mur non bloqué (%d)" % ed.pack["levels"][0]["gates"].size())
	# ajoute une ouverture (comme l'outil Ouverture) puis la creuse
	ed.set_selection(0, "gate", String(gate["id"]))
	ed.gate_add_hole(0.0, 0.0, 60.0, 60.0)
	ed.resize_gate_hole(40.0, -20.0, 130.0, 110.0)
	var h0: Dictionary = gate["holes"][0]
	if absf(float(h0["w"]) - 260.0) > 0.5 or absf(float(h0["h"]) - 220.0) > 0.5:
		_fail("resize_gate_hole: taille ouverture fausse (%f x %f)" % [h0["w"], h0["h"]])

	# --- déplacer l'ouverture sous-sélectionnée (taille inchangée) ---
	ed.move_selected_world(60.0, -40.0)
	if absf(float(h0["x"]) - 60.0) > 0.5 or absf(float(h0["y"]) + 40.0) > 0.5:
		_fail("move gate: ouverture non déplacée %s" % str(h0))
	if absf(float(h0["w"]) - 260.0) > 0.5:
		_fail("move gate: le déplacement a modifié la taille")

	# --- MULTI-OUVERTURES : ajouter une 2e ouverture au mur ---
	var n_holes: int = gate["holes"].size()
	ed.gate_add_hole(180.0, 30.0, 70.0, 90.0)
	if gate["holes"].size() != n_holes + 1:
		_fail("gate_add_hole: 2e ouverture non ajoutée (%d)" % gate["holes"].size())
	if ed.hole_sel() != gate["holes"].size() - 1:
		_fail("gate_add_hole: nouvelle ouverture non sous-sélectionnée")
	# le champ du jeu reflète 2 ouvertures pour ce mur
	var multi_ok := false
	for cg in g.gates:
		if cg.get("holes") != null and cg["holes"].size() == 2 and absf(float(cg["z"]) - 2600.0) < 1.0:
			multi_ok = true
	if not multi_ok:
		_fail("game.gates ne reflète pas le mur à 2 ouvertures")
	# supprimer l'ouverture → retour à 1 ; supprimer la DERNIÈRE = LÉGAL (mur redevient PLEIN),
	# et surtout le MUR lui-même reste (le bug « supprimer une ouverture supprime le mur »).
	ed.gate_delete_hole()
	if gate["holes"].size() != 1:
		_fail("gate_delete_hole: devrait revenir à 1 ouverture")
	ed.set_hole_sel(0)
	var n_gates_before: int = ed.pack["levels"][0]["gates"].size()
	ed.gate_delete_hole()   # dernière ouverture → mur PLEIN, mur CONSERVÉ
	if gate["holes"].size() != 0:
		_fail("gate_delete_hole: la dernière ouverture devrait pouvoir être supprimée (mur plein)")
	if ed.pack["levels"][0]["gates"].size() != n_gates_before:
		_fail("gate_delete_hole: LE MUR a été supprimé avec l'ouverture (interdit)")
	if String(ed._selection["kind"]) != "gate":
		_fail("gate_delete_hole: le mur devrait rester sélectionné")
	ed.gate_add_hole(0.0, 0.0, 220.0, 220.0)   # on remet une ouverture pour la suite du test

	# --- suppression ---
	ed.delete_selection()
	if ed.selected_entity() != null:
		_fail("delete_selection: entité toujours présente")

	# --- deux niveaux : editor_span & rebuild absolus ---
	ed.pack["levels"].append(EditorLevel.default_level(1))   # niveau 2 (VIDE)
	ed._apply_pack()
	if absf(g.editor_span() - 2.0 * C.STAGE_SPAN) > 0.5:
		_fail("editor_span faux pour 2 niveaux: %f" % g.editor_span())
	ed.select_level(1)
	if ed._level != 1 or absf(g.playerZ - C.STAGE_SPAN) > 0.5:
		_fail("select_level : le niveau admin et sa caméra doivent rester synchronisés")
	ed.select_level(0)
	# place un cube dans le NIVEAU 2 (z absolu > STAGE_SPAN) → vérifie le rebuild en z absolu
	ed._tool = "cube"
	ed.place_at(C.STAGE_SPAN + 3000.0, 0.0, 0.0)
	var has_far := false
	for o in g.obstacles:
		if float(o["z"]) >= C.STAGE_SPAN:      # obstacle du niveau 2 (base = STAGE_SPAN)
			has_far = true
	if not has_far:
		_fail("editor_rebuild n'a pas placé le niveau 2 en z absolu")

	# --- UNDO / REDO ---
	var before_undo: int = ed.pack["levels"][0]["obstacles"].size()
	ed._tool = "cube"
	ed.place_at(3000.0, 0.0, 0.0)
	if ed.pack["levels"][0]["obstacles"].size() != before_undo + 1:
		_fail("undo-setup: cube non posé")
	ed.undo()
	if ed.pack["levels"][0]["obstacles"].size() != before_undo:
		_fail("undo: le cube n'a pas été retiré (%d)" % ed.pack["levels"][0]["obstacles"].size())
	ed.redo()
	if ed.pack["levels"][0]["obstacles"].size() != before_undo + 1:
		_fail("redo: le cube n'a pas été remis (%d)" % ed.pack["levels"][0]["obstacles"].size())

	# --- CASSABLE (attribut) : s'applique aux cubes ET aux murs, pas un type d'objet ---
	ed._tool = "cube"
	ed.place_at(4000.0, 0.0, 0.0)
	var cassable_obs: Array = ed.pack["levels"][0]["obstacles"]
	var cube_c: Dictionary = cassable_obs[cassable_obs.size() - 1]
	# par défaut un cube posé est PLEIN (non cassable → pas de hp de casse)
	for o in g.obstacles:
		if absf(float(o["z"]) - 4000.0) < 1.0 and o.get("hp") != null:
			_fail("cube posé devrait être PLEIN par défaut (hp null)")
	# TAILLE 3D : largeur X (w), hauteur Y (h), PROFONDEUR Z (d) — les 3 axes réglables et propagés au jeu
	cube_c["cassable"] = true
	cube_c["hp"] = 5
	cube_c["w"] = 130.0; cube_c["h"] = 90.0; cube_c["d"] = 350.0
	ed._apply_pack()
	var cube_cassable_ok := false
	var cube_3d_ok := false
	for o in g.obstacles:
		if absf(float(o["z"]) - 4000.0) < 1.0 and bool(o.get("cassable")) and int(o.get("hp", 0)) == 5:
			cube_cassable_ok = true
			cube_3d_ok = absf(float(o.get("w", 0)) - 130.0) < 0.5 and absf(float(o.get("h", 0)) - 90.0) < 0.5 and absf(float(o.get("d", 0)) - 350.0) < 0.5
	if not cube_3d_ok:
		_fail("obstacle : taille 3 axes (w=130,h=90,d=350) non propagée au jeu")
	if not cube_cassable_ok:
		_fail("cube cassable: attribut non propagé au jeu (cassable+hp=5)")

	# un MUR peut aussi être cassable (même attribut)
	ed._tool = "gate"
	ed.place_at(4600.0, 0.0, 0.0)
	var gc_list: Array = ed.pack["levels"][0]["gates"]
	var gate_c: Dictionary = gc_list[gc_list.size() - 1]
	gate_c["cassable"] = true
	gate_c["hp"] = 6
	ed._apply_pack()
	var wall_cassable_ok := false
	for cg in g.gates:
		if absf(float(cg["z"]) - 4600.0) < 1.0 and bool(cg.get("cassable")) and int(cg.get("hp", 0)) == 6:
			wall_cassable_ok = true
	if not wall_cassable_ok:
		_fail("mur cassable: attribut non propagé au jeu (cassable+hp=6)")

	# --- ÉPAISSEUR + FORME (demi/quart) du mur ---
	ed._tool = "gate"
	ed.place_at(5200.0, 0.0, 0.0)
	var gt_list: Array = ed.pack["levels"][0]["gates"]
	var gate_t: Dictionary = gt_list[gt_list.size() - 1]
	# mur PLEIN par défaut : 0 ouverture, épaisseur par défaut
	if gate_t["holes"].size() != 0:
		_fail("mur par défaut = PLEIN (0 ouverture)")
	if absf(float(gate_t.get("thick", 0.0)) - EditorLevel.WALL_THICK_DEF) > 0.5:
		_fail("épaisseur par défaut manquante (%s)" % str(gate_t.get("thick")))
	gate_t["thick"] = 500.0
	gate_t["cover"] = "gauche"   # PLEIN à gauche → OUVERT à droite
	ed._apply_pack()
	var thick_ok := false
	var cover_ok := false
	for cg in g.gates:
		if absf(float(cg["z"]) - 5200.0) < 1.0:
			thick_ok = absf(float(cg.get("thick", 0.0)) - 500.0) < 0.5
			# la FORME "gauche" injecte >=1 ouverture (la moitié droite) → la balle passe à DROITE, bloquée à GAUCHE
			var ops := Level.gate_openings(cg, 0.0, {"HALF_W": C.HALF_W_PORTRAIT, "HALF_H": C.HALF_H_PORTRAIT})
			var passes_right := false
			var passes_left := false
			for op in ops:
				if absf(float(C.HALF_W_PORTRAIT) * 0.6 - float(op["x"])) <= float(op["hw"]) - C.BALL_R:
					passes_right = true
				if absf(-float(C.HALF_W_PORTRAIT) * 0.6 - float(op["x"])) <= float(op["hw"]) - C.BALL_R:
					passes_left = true
			cover_ok = passes_right and not passes_left
	if not thick_ok:
		_fail("épaisseur du mur non propagée (500)")
	if not cover_ok:
		_fail("forme 'gauche' : la balle devrait passer à DROITE et être bloquée à GAUCHE")

	# --- PAVÉ de TAILLE LIBRE : mur étroit centré (w=200) → balle bloquée au CENTRE, passe sur les CÔTÉS ---
	ed._tool = "gate"
	ed.place_at(5800.0, 0.0, 0.0)
	var gsz_list: Array = ed.pack["levels"][0]["gates"]
	var gate_sz: Dictionary = gsz_list[gsz_list.size() - 1]
	gate_sz["cover"] = "plein"
	gate_sz["w"] = 200.0   # étroit, centré
	gate_sz["h"] = float(C.HALF_H_PORTRAIT) * 2.0
	ed._apply_pack()
	var size_ok := false
	for cg in g.gates:
		if absf(float(cg["z"]) - 5800.0) < 1.0:
			var ops2 := Level.gate_openings(cg, 0.0, {"HALF_W": C.HALF_W_PORTRAIT, "HALF_H": C.HALF_H_PORTRAIT})
			var pass_center := false
			var pass_side := false
			for op in ops2:
				if absf(0.0 - float(op["x"])) <= float(op["hw"]) - C.BALL_R:
					pass_center = true
				if absf(-float(C.HALF_W_PORTRAIT) * 0.7 - float(op["x"])) <= float(op["hw"]) - C.BALL_R:
					pass_side = true
			size_ok = pass_side and not pass_center
	if not size_ok:
		_fail("taille libre (w=200 centré) : la balle devrait passer sur les CÔTÉS et être bloquée au CENTRE")

	# --- DUPLIQUER / COPIER-COLLER ---
	ed._tool = "cube"
	ed.place_at(6400.0, 50.0, -30.0)
	var dobs: Array = ed.pack["levels"][0]["obstacles"]
	var orig: Dictionary = dobs[dobs.size() - 1]
	orig["w"] = 111.0   # marqueur de géométrie à recopier
	ed.set_selection(0, "obstacle", String(orig["id"]))
	var n_before_dup: int = dobs.size()
	ed.duplicate_selection()
	if ed.pack["levels"][0]["obstacles"].size() != n_before_dup + 1:
		_fail("dupliquer: obstacle non cloné (%d)" % ed.pack["levels"][0]["obstacles"].size())
	var clone: Dictionary = ed.pack["levels"][0]["obstacles"][ed.pack["levels"][0]["obstacles"].size() - 1]
	if String(clone["id"]) == String(orig["id"]):
		_fail("dupliquer: le clone doit avoir un id DIFFÉRENT")
	if absf(float(clone["w"]) - 111.0) > 0.5:
		_fail("dupliquer: géométrie non recopiée (w)")
	if ed._selection["kind"] != "obstacle" or String(ed._selection["id"]) != String(clone["id"]):
		_fail("dupliquer: le clone doit devenir la sélection")
	# gate : le clone doit respecter l'anti mur-sur-mur (>=160 en z)
	ed._tool = "gate"
	ed.place_at(7000.0, 0.0, 0.0)
	var dgl: Array = ed.pack["levels"][0]["gates"]
	var og: Dictionary = dgl[dgl.size() - 1]
	ed.set_selection(0, "gate", String(og["id"]))
	var ogz := float(og["z"])
	ed.duplicate_selection()
	var gclone: Dictionary = ed.pack["levels"][0]["gates"][ed.pack["levels"][0]["gates"].size() - 1]
	if float(gclone["z"]) - ogz < 160.0:
		_fail("dupliquer mur: clone trop proche (mur-sur-mur) z=%f vs %f" % [gclone["z"], ogz])

	# --- OUTLINER : la liste contient TOUS les éléments du niveau ; taper une ligne sélectionne ---
	ed._rebuild_entity_list()
	var lvl0: Dictionary = ed.pack["levels"][0]
	var total: int = lvl0["gates"].size() + lvl0["obstacles"].size() + lvl0["powerups"].size() + lvl0["magnets"].size()
	if ed._entityRows.size() != total:
		_fail("outliner: %d lignes pour %d éléments" % [ed._entityRows.size(), total])
	if total > 0:
		ed._pick_entity_row(0)
		var r0: Dictionary = ed._entityRows[0]
		if ed._selection["kind"] != r0["kind"] or String(ed._selection["id"]) != String(r0["id"]):
			_fail("outliner: taper la ligne 0 doit sélectionner l'élément correspondant")

	# --- COULEUR : mur colorable (propagation au cœur) + PIPETTE (prélève la couleur d'un autre élément) ---
	gate_c["color"] = "ff8800"
	ed._apply_pack()
	var wall_color_ok := false
	for cg in g.gates:
		if absf(float(cg["z"]) - 4600.0) < 1.0 and String(cg.get("color", "")) == "ff8800":
			wall_color_ok = true
	if not wall_color_ok:
		_fail("couleur mur : non propagée au cœur (ff8800)")
	# pipette : l'obstacle sélectionné prélève la couleur du mur
	ed.set_selection(0, "obstacle", String(orig["id"]))
	ed._pipetteKey = "color"
	if not ed.pipette_active():
		_fail("pipette : devrait être armée")
	ed.pipette_pick(0, "gate", String(gate_c["id"]))
	if String(orig.get("color", "")) != "ff8800":
		_fail("pipette : la couleur du mur n'a pas été prélevée (%s)" % str(orig.get("color")))
	if ed.pipette_active():
		_fail("pipette : devrait être désarmée après le prélèvement")
	# pipette sur un LOOT sans couleur perso → couleur signature du type
	ed._pipetteKey = "color"
	var lt_list: Array = ed.pack["levels"][0]["powerups"]
	if lt_list.size() > 0:
		ed.pipette_pick(0, "loot", String(lt_list[0]["id"]))
		if String(orig.get("color", "")) == "" or String(orig.get("color", "")) == "ff8800":
			_fail("pipette loot : couleur signature non prélevée (%s)" % str(orig.get("color")))
	else:
		ed._pipetteKey = ""

	# --- P1.4 STATUT de niveau : invisible du cœur + transitions (édit→brouillon, Valider, test→testé) ---
	var lvlA := EditorLevel.normalize_level({"gates": [{"id": "g", "z": 1000.0, "holes": []}]}, 0)
	var lvlB := lvlA.duplicate(true)
	lvlB["status"] = "valide"
	var chA := EditorLevel.level_to_chunk(lvlA, 0, {"HALF_W": C.HALF_W_PORTRAIT, "HALF_H": C.HALF_H_PORTRAIT})
	var chB := EditorLevel.level_to_chunk(lvlB, 0, {"HALF_W": C.HALF_W_PORTRAIT, "HALF_H": C.HALF_H_PORTRAIT})
	if JSON.stringify(chA) != JSON.stringify(chB):
		_fail("status : la clé FUITE dans level_to_chunk (golden en danger)")
	# Le niveau de banc d'essai contient volontairement plusieurs murs pleins :
	# la validation doit désormais les refuser au lieu de certifier un niveau piégé.
	ed._validate_level()
	if String(ed._current_level().get("status", "")) == "valide":
		_fail("Valider : un niveau avec passages rouges ne doit jamais être validé")
	# Vérifie aussi le chemin positif sur une toile vierge temporaire.
	var work_level := ed._level
	ed.pack["levels"].append(EditorLevel.default_level(ed.pack["levels"].size()))
	ed._level = ed.pack["levels"].size() - 1
	ed._apply_pack()
	ed._validate_level()
	if String(ed._current_level().get("status", "")) != "valide":
		_fail("Valider : statut non appliqué sur un niveau sans erreur")
	ed._tool = "cube"
	ed.place_at(ed._level_base() + 1000.0, 0.0, 0.0)   # édition → retour brouillon
	if String(ed._current_level().get("status", "")) != "brouillon":
		_fail("statut : une édition devrait repasser le niveau en brouillon")
	ed.pack["levels"].remove_at(ed._level)
	ed._level = work_level
	ed._apply_pack()

	# --- P1.3 LINT : mur PLEIN = infranchissable signalé ; mur avec vrai trou = OK ---
	ed._tool = "gate"
	ed.place_at(8200.0, 0.0, 0.0)   # mur plein (0 ouverture)
	var lint_gate: Dictionary = ed.pack["levels"][0]["gates"][ed.pack["levels"][0]["gates"].size() - 1]
	ed._apply_pack()
	if not ed._lintBad.has(String(lint_gate["id"])):
		_fail("lint : mur PLEIN non signalé infranchissable")
	ed.set_selection(0, "gate", String(lint_gate["id"]))
	ed.gate_add_hole(0.0, 0.0, 300.0, 300.0)   # vrai trou (300 > 2*BALL_R)
	if ed._lintBad.has(String(lint_gate["id"])):
		_fail("lint : mur avec ouverture 300x300 signalé à tort")

	# --- P1.1/P1.2 TEST CONTEXTUEL : contexte sauvé, restauré à l'identique, verdict + statut « testé » ---
	g.playerZ = 5000.0
	ed._tool = "loot"
	ed.set_selection(0, "gate", String(lint_gate["id"]))
	ed._test_level(true)   # play D'ICI
	if not ed.test_mode or ed.active:
		_fail("test : test_mode devrait être actif, éditeur fermé")
	if not g.infiniteLives:
		_fail("test d'ici : vies infinies attendues")
	if absf(g.playerZ - 5000.0) > 1.0:
		_fail("test d'ici : le run devrait démarrer au curseur (z=%f)" % g.playerZ)
	g.playerZ = 8000.0   # franchit la section (>2500)
	if not ed.test_should_end():
		_fail("test d'ici : section franchie → le run devrait se terminer")
	ed.resume_from_test(true)
	if ed.test_mode or not ed.active:
		_fail("resume : l'éditeur devrait être rouvert")
	if absf(g.playerZ - 5000.0) > 1.0 or ed._tool != "loot" or String(ed._selection["id"]) != String(lint_gate["id"]):
		_fail("resume : contexte NON restauré (z=%f outil=%s sel=%s)" % [g.playerZ, ed._tool, str(ed._selection)])
	if g.infiniteLives:
		_fail("resume : vies infinies devraient être coupées")
	if String(ed._current_level().get("status", "")) != "teste":
		_fail("resume : un test terminé devrait marquer le niveau « testé » (%s)" % str(ed._current_level().get("status")))

	# --- P2.1 MULTI-SÉLECTION : groupe → déplacement delta, duplication, suppression (1 undo) ---
	ed._tool = "cube"
	ed.place_at(9000.0, -120.0, 0.0)
	ed.place_at(9000.0, 120.0, 0.0)
	var obsArr: Array = ed.pack["levels"][0]["obstacles"]
	var m1: Dictionary = obsArr[obsArr.size() - 2]
	var m2: Dictionary = obsArr[obsArr.size() - 1]
	ed.set_multi_selection([{"kind": "obstacle", "id": String(m1["id"])}, {"kind": "obstacle", "id": String(m2["id"])}])
	if not ed.multi_active():
		_fail("multi : groupe de 2 non actif")
	var x1a := float(m1["x"]); var x2a := float(m2["x"])
	ed.move_selected_world(x1a + 60.0, 0.0)   # déplace le PRINCIPAL de +60 → le groupe suit
	if absf(float(m1["x"]) - (x1a + 60.0)) > 0.5 or absf(float(m2["x"]) - (x2a + 60.0)) > 0.5:
		_fail("multi : déplacement de groupe non appliqué (%.1f / %.1f)" % [m1["x"], m2["x"]])
	var n_obs_before := obsArr.size()
	ed.duplicate_selection()
	if ed.pack["levels"][0]["obstacles"].size() != n_obs_before + 2:
		_fail("multi : duplication de groupe → +2 attendus")
	if not ed.multi_active():
		_fail("multi : les clones devraient former le nouveau groupe")
	ed._delete_selected()
	if ed.pack["levels"][0]["obstacles"].size() != n_obs_before:
		_fail("multi : suppression de groupe → retour au compte initial")
	ed.undo()
	if ed.pack["levels"][0]["obstacles"].size() != n_obs_before + 2:
		_fail("multi : la suppression de groupe doit être UN SEUL cran d'undo")

	# --- P2.2 MOTIFS : sauver la sélection, survivre à normalize_pack, estamper au curseur ---
	ed.set_multi_selection([{"kind": "obstacle", "id": String(m1["id"])}, {"kind": "obstacle", "id": String(m2["id"])}])
	var nlib := (ed.pack.get("library", []) as Array).size()
	ed.save_selection_as_motif()
	if (ed.pack["library"] as Array).size() != nlib + 1:
		_fail("motif : non sauvé dans la bibliothèque")
	var round := EditorLevel.normalize_pack(ed.pack)
	if (round["library"] as Array).size() != nlib + 1:
		_fail("motif : la bibliothèque ne survit PAS à normalize_pack (export/import)")
	var n_before_stamp: int = ed.pack["levels"][0]["obstacles"].size()
	g.playerZ = 2000.0   # curseur → estampe vers z=2820
	ed.stamp_motif(nlib)
	if ed.pack["levels"][0]["obstacles"].size() != n_before_stamp + 2:
		_fail("motif : estampage → +2 obstacles attendus (%d)" % ed.pack["levels"][0]["obstacles"].size())
	if not ed.multi_active():
		_fail("motif : le groupe estampé devrait être sélectionné")
	var stamped: Dictionary = ed.pack["levels"][0]["obstacles"][ed.pack["levels"][0]["obstacles"].size() - 1]
	if absf(float(stamped["z"]) - 2820.0) > 1.0:
		_fail("motif : z d'estampage attendu ~2820 (curseur+820), obtenu %.1f" % float(stamped["z"]))

	# --- P2.3 PEINTURE : session = 1 seul undo + pas de doublon sur la même case ---
	ed._tool = "cube"
	var n0: int = ed.pack["levels"][0]["obstacles"].size()
	var u0: int = ed._undo.size()
	ed.begin_paint()
	ed.place_at(10200.0, -120.0, 0.0)
	ed.place_at(10200.0, 0.0, 0.0)
	ed.place_at(10200.0, 120.0, 0.0)
	ed.place_at(10200.0, 120.0, 0.0)   # même case → no-op
	ed.end_paint()
	if ed.pack["levels"][0]["obstacles"].size() != n0 + 3:
		_fail("peinture : 3 cubes attendus (doublon ignoré), obtenu %d" % (ed.pack["levels"][0]["obstacles"].size() - n0))
	if ed._undo.size() != u0 + 1:
		_fail("peinture : la session devrait coûter UN SEUL cran d'undo (%d)" % (ed._undo.size() - u0))
	ed.undo()
	if ed.pack["levels"][0]["obstacles"].size() != n0:
		_fail("peinture : un undo devrait retirer TOUTE la traînée")
	ed.redo()

	# --- P2.4 RÉPÉTER ×N : clones en profondeur, groupe sélectionné ---
	var robs: Array = ed.pack["levels"][0]["obstacles"]
	var rsrc: Dictionary = robs[robs.size() - 1]
	ed.set_selection(0, "obstacle", String(rsrc["id"]))
	var nr: int = robs.size()
	ed.repeat_selection(3)
	if ed.pack["levels"][0]["obstacles"].size() != nr + 3:
		_fail("répéter ×3 : +3 attendus (%d)" % (ed.pack["levels"][0]["obstacles"].size() - nr))
	var rlast: Dictionary = ed.pack["levels"][0]["obstacles"][ed.pack["levels"][0]["obstacles"].size() - 1]
	if absf(float(rlast["z"]) - (float(rsrc["z"]) + 900.0)) > 1.0:
		_fail("répéter : dernier clone attendu à z+900 (obtenu %.0f vs %.0f)" % [rlast["z"], float(rsrc["z"]) + 900.0])
	if not ed.multi_active():
		_fail("répéter : les clones devraient former un groupe")

	# --- P4.1 COULEUR AUX SIMILAIRES : 1 tap recolore tous les éléments du même type du niveau ---
	var all_obs: Array = ed.pack["levels"][0]["obstacles"]
	var csrc: Dictionary = all_obs[all_obs.size() - 1]
	ed.set_selection(0, "obstacle", String(csrc["id"]))
	csrc["color"] = "32ff96"
	ed.apply_color_to_similar("color")
	var all_colored := true
	for o in all_obs:
		if String(o.get("color", "")) != "32ff96":
			all_colored = false
	if not all_colored:
		_fail("couleur aux similaires : tous les obstacles devraient être 32ff96")

	# --- P3.1 PAGER : saut de niveau = curseur à l'entrée, sélection nettoyée ---
	ed.pack["levels"].append(EditorLevel.default_level(ed.pack["levels"].size()))
	ed._apply_pack()
	ed.goto_level_index(ed.pack["levels"].size() - 1)
	if ed.level_index() != ed.pack["levels"].size() - 1:
		_fail("pager : index de niveau non appliqué")
	if absf(g.playerZ - float(ed.level_index()) * C.STAGE_SPAN) > 1.0:
		_fail("pager : curseur pas à l'entrée du niveau (z=%f)" % g.playerZ)
	if ed.multi_active() or String(ed._selection["kind"]) != "":
		_fail("pager : la sélection devrait être nettoyée")
	ed.goto_level_index(0)

	# --- BACKLOG FINAL : récents, temps auteur, gomme ---
	# récents : push + dédup + cap 6, et survit à normalize_pack
	ed._push_recent("ff1a8c")
	ed._push_recent("00e1ff")
	ed._push_recent("ff1a8c")   # re-push = remonte en tête, pas de doublon
	if String(ed.pack["recent_colors"][0]) != "ff1a8c" or (ed.pack["recent_colors"] as Array).size() != 2:
		_fail("récents : dédup/tête attendus (%s)" % str(ed.pack["recent_colors"]))
	if (EditorLevel.normalize_pack(ed.pack)["recent_colors"] as Array).size() != 2:
		_fail("récents : ne survivent pas à normalize_pack")
	# temps auteur : test COMPLET du niveau → author_time stocké (test d'ici → NON)
	ed.goto_level_index(0)
	ed._test_level(false)
	g.time = 42.5
	g.status = "win"
	ed.resume_from_test(true)
	if absf(float(ed._current_level().get("author_time", 0.0)) - 42.5) > 0.2:
		_fail("temps auteur : 42.5 attendu (%s)" % str(ed._current_level().get("author_time")))
	# gomme : session drag = 1 undo, efface les cubes traversés
	ed._tool = "cube"
	ed.place_at(11400.0, -120.0, 0.0)
	ed.place_at(11400.0, 120.0, 0.0)
	var eobs: Array = ed.pack["levels"][0]["obstacles"]
	var g1: Dictionary = eobs[eobs.size() - 2]
	var g2: Dictionary = eobs[eobs.size() - 1]
	var ne0 := eobs.size()
	var ue0: int = ed._undo.size()
	ed.erase_element(0, "obstacle", String(g1["id"]))   # press
	ed.erase_element(0, "obstacle", String(g2["id"]))   # drag
	ed.end_paint()
	if ed.pack["levels"][0]["obstacles"].size() != ne0 - 2:
		_fail("gomme : 2 cubes auraient dû disparaître")
	if ed._undo.size() != ue0 + 1:
		_fail("gomme : la session devrait coûter UN SEUL undo (%d)" % (ed._undo.size() - ue0))
	ed.undo()
	if ed.pack["levels"][0]["obstacles"].size() != ne0:
		_fail("gomme : un undo devrait tout restaurer")

	# --- LONGUEURS PAR NIVEAU : bases cumulées, stage(), placement et clamps suivent le span ---
	var g6 := Game.new()
	g6.set_seed("SPANTEST")
	g6.start_game(1, 0.0)
	var ed6 := LevelEditorOverlay.new()
	root.add_child(ed6)
	ed6.pack = EditorLevel.normalize_pack({"levels": [
		{"span": 7200.0, "gates": [], "obstacles": [], "powerups": [], "magnets": []},
		{"span": 21600.0, "gates": [], "obstacles": [], "powerups": [], "magnets": []},
		{"gates": [], "obstacles": [], "powerups": [], "magnets": []},   # défaut 14400
	]})
	ed6.setup(g6)
	ed6.active = true
	ed6._apply_pack()
	if absf(g6.editor_level_base(1) - 7200.0) > 0.5 or absf(g6.editor_level_base(2) - 28800.0) > 0.5:
		_fail("spans : bases cumulées fausses (%.0f / %.0f)" % [g6.editor_level_base(1), g6.editor_level_base(2)])
	if absf(g6.editor_span() - 43200.0) > 0.5:
		_fail("spans : longueur totale attendue 43200 (%.0f)" % g6.editor_span())
	g6.playerZ = 8000.0   # dans le niveau 2 (7200..28800)
	if g6.stage() != 2:
		_fail("spans : stage() devrait être 2 à z=8000 (obtenu %d)" % g6.stage())
	ed6._tool = "cube"
	ed6.place_at(9000.0, 0.0, 0.0)   # niveau 2, z local 1800
	var sp_obs: Array = ed6.pack["levels"][1]["obstacles"]
	if sp_obs.size() != 1 or absf(float(sp_obs[0]["z"]) - 1800.0) > 0.5:
		_fail("spans : place_at(9000) attendu niveau 2 z local 1800 (%s)" % str(sp_obs))
	# le champ moteur reflète le z ABSOLU (base 7200 + 1800)
	var found_abs := false
	for o in g6.obstacles:
		if absf(float(o["z"]) - 9000.0) < 1.0:
			found_abs = true
	if not found_abs:
		_fail("spans : obstacle absent du champ à z absolu 9000")
	# clamp au span COURT : nudge très loin dans le niveau 1 (span 7200) → ≤ 7080
	ed6.set_multi_selection([])
	ed6._tool = "cube"
	ed6.place_at(3000.0, 0.0, 0.0)
	var sp1: Dictionary = ed6.pack["levels"][0]["obstacles"][0]
	ed6.set_selection(0, "obstacle", String(sp1["id"]))
	ed6.nudge_selected_z(9.0e9)
	if float(sp1["z"]) > 7200.0 - 119.0:
		_fail("spans : nudge devrait clamper au span du niveau 1 (z=%.0f)" % float(sp1["z"]))

	# --- ANTI-DOUBLON d'ouverture : le même tap (double événement tactile) ne crée qu'UN trou ---
	ed._tool = "gate"
	ed.place_at(12600.0, 0.0, 0.0)
	var dg_list: Array = ed.pack["levels"][0]["gates"]
	var dgate: Dictionary = dg_list[dg_list.size() - 1]
	ed.set_selection(0, "gate", String(dgate["id"]))
	ed.add_hole_to_gate(0, String(dgate["id"]), 50.0, 50.0, 60.0, 60.0)
	ed.add_hole_to_gate(0, String(dgate["id"]), 50.0, 50.0, 60.0, 60.0)   # double événement → no-op
	if (dgate["holes"] as Array).size() != 1:
		_fail("anti-doublon : le double tap a créé %d ouvertures (attendu 1)" % (dgate["holes"] as Array).size())

	# --- PORTE CYCLIQUE : réglages respectés (ouvert 2s → ferme 0.5s → fermé 1.5s → rouvre 0.5s) ---
	var door_lvl := EditorLevel.normalize_level({"gates": [{"id": "gd", "z": 1000.0,
		"holes": [{"x": 0.0, "y": 0.0, "w": 300.0, "h": 300.0, "mode": "porte", "axis": "x",
			"open_t": 2.0, "close_t": 1.5, "trans_t": 0.5, "phase": 0.0}]}]}, 0)
	var door_ch := EditorLevel.level_to_chunk(door_lvl, 0, {"HALF_W": C.HALF_W_PORTRAIT, "HALF_H": C.HALF_H_PORTRAIT})
	var dgate2: Dictionary = door_ch["gates"][0]
	var dims2 := {"HALF_W": float(C.HALF_W_PORTRAIT), "HALF_H": float(C.HALF_H_PORTRAIT)}
	var op_open: Dictionary = Level.gate_openings(dgate2, 1.0, dims2)[0]    # t=1.0 → plateau OUVERT
	var op_closed: Dictionary = Level.gate_openings(dgate2, 3.2, dims2)[0]  # t=3.2 → plateau FERMÉ (2.5..4.0)
	var op_reopen: Dictionary = Level.gate_openings(dgate2, 5.5, dims2)[0]  # t=5.5 → cycle 4.5 → ct=1.0 OUVERT
	if float(op_open["hw"]) < 140.0:
		_fail("porte : devrait être OUVERTE à t=1 (hw=%.1f)" % float(op_open["hw"]))
	if float(op_closed["hw"]) > 5.0:
		_fail("porte : devrait être FERMÉE à t=3.2 (hw=%.1f)" % float(op_closed["hw"]))
	if float(op_reopen["hw"]) < 140.0:
		_fail("porte : devrait être ROUVERTE au cycle suivant t=5.5 (hw=%.1f)" % float(op_reopen["hw"]))

	print("✅ EDITOR BUILD OK" if ok else "❌ EDITOR BUILD FAIL")
	quit(0 if ok else 1)
