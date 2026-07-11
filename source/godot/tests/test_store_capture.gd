## Contrat de répétition des captures App Store : formats, scènes, isolation et HUD tactile.
extends SceneTree

const Hud3D := preload("res://hud3d.gd")

const PLAN_PATH := "res://assets/appstore/store_capture_plan.tsv"
const SCENES := ["title", "tunnel", "boost", "daily", "map", "editor", "accessibility"]

var _ok := true


func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  ✗ " + message)


func _read(path: String) -> String:
	var file := FileAccess.open(path, FileAccess.READ)
	_check(file != null, "%s lisible" % path)
	if file == null:
		return ""
	var text := file.get_as_text()
	file.close()
	return text


func _initialize() -> void:
	var ids := {}
	var device_counts := {"iphone-6.9": 0, "ipad-13": 0}
	var scene_counts := {}
	var rows := 0
	var plan := _read(PLAN_PATH)
	_check(not plan.contains("admin") and not plan.contains("sandbox"), "plan sans outil admin ni sandbox commercial")
	for raw_line in plan.split("\n"):
		var line := String(raw_line).strip_edges()
		if line == "" or line.begins_with("#"):
			continue
		var columns := line.split("|", false)
		_check(columns.size() == 7, "ligne de plan à sept colonnes")
		if columns.size() != 7:
			continue
		var capture_id := String(columns[0])
		var device := String(columns[1])
		var orientation := String(columns[2])
		var logical_w := String(columns[3]).to_int()
		var logical_h := String(columns[4]).to_int()
		var scale := String(columns[5]).to_int()
		var scene := String(columns[6])
		_check(not ids.has(capture_id), "identifiant unique : %s" % capture_id)
		ids[capture_id] = true
		_check(device_counts.has(device), "appareil autorisé : %s" % device)
		if device_counts.has(device):
			device_counts[device] = int(device_counts[device]) + 1
		_check(scene in SCENES, "scène autorisée : %s" % scene)
		scene_counts[scene] = int(scene_counts.get(scene, 0)) + 1
		_check(scale == (3 if device == "iphone-6.9" else 2), "échelle native cohérente : %s" % capture_id)
		_check((logical_h > logical_w) == (orientation == "portrait"), "orientation cohérente : %s" % capture_id)
		var physical := Vector2i(logical_w * scale, logical_h * scale)
		var expected: Vector2i = {
			"iphone-6.9|portrait": Vector2i(1320, 2868),
			"iphone-6.9|landscape": Vector2i(2868, 1320),
			"ipad-13|portrait": Vector2i(2064, 2752),
			"ipad-13|landscape": Vector2i(2752, 2064),
		}.get("%s|%s" % [device, orientation], Vector2i.ZERO)
		_check(physical == expected, "pixels App Store exacts : %s" % capture_id)
		rows += 1

	_check(rows == 10, "dix captures planifiées")
	_check(int(device_counts["iphone-6.9"]) == 5 and int(device_counts["ipad-13"]) == 5, "cinq captures par famille")
	for scene in SCENES:
		_check(int(scene_counts.get(scene, 0)) >= 1, "couverture scène %s" % scene)
	_check(int(scene_counts.get("title", 0)) == 2 and int(scene_counts.get("tunnel", 0)) == 2 and int(scene_counts.get("editor", 0)) == 2, "scènes structurantes déclinées iPhone/iPad")

	var main_source := _read("res://main3d.gd")
	_check(main_source.contains("not OS.is_debug_build()"), "capture boutique bornée aux builds Debug")
	_check(main_source.contains("Progression.default_profile() if _storeCaptureMode"), "profil joueur remplacé en mémoire")
	_check(main_source.contains("STORE_CAPTURE_DAILY_ID if _storeCaptureRehearsal"), "date fixe limitée aux répétitions locales")
	_check(main_source.contains("if not _storeCaptureMode:\n\t\tcommerce.setup"), "StoreKit non initialisé pendant la capture")
	_check(main_source.contains("if not _storeCaptureMode:\n\t\tgame_center.setup"), "Game Center non initialisé pendant la capture")
	_check(main_source.contains("_storeCaptureFrozen"), "gameplay de composition gelé")
	_check(main_source.contains("APERÇU LOCAL · REMPLACER PAR UNE CAPTURE iOS"), "répétitions visiblement non publiables")
	_check(main_source.contains("_cleanup_store_capture_files"), "fichiers temporaires éditeur nettoyés")
	_check(main_source.contains("return _hud.editor_button_rect(sz)") and main_source.contains("return _hud.quit_button_rect(sz)"), "hitboxes en jeu alignées sur les boutons dessinés")
	var map_start := main_source.find("func _prepare_store_map()")
	var map_end := main_source.find("func _prepare_store_editor()", map_start)
	var map_source := main_source.substr(map_start, map_end - map_start) if map_start >= 0 and map_end > map_start else ""
	_check(not map_source.contains("full_game_unlocked") and not map_source.contains("remove_ads"), "carte de cadrage sans droit commercial temporaire")
	_check(main_source.contains("_storeCaptureScene == \"map\" and mode == \"generated\""), "carte complète obtenue par nombre de stages, sans entitlement")

	var script := _read("res://capture-store-previews.sh")
	for token in ["--rendering-method mobile", "--capture-rehearsal", "PREVIEW_ONLY", "/usr/bin/sips", "grep -q '^ERROR:'"]:
		_check(script.contains(token), "pipeline contient %s" % token)
	var artifact_verifier := _read("res://verify-admin-artifact.sh")
	_check(artifact_verifier.contains("store_capture_plan\\.tsv") and artifact_verifier.contains("PREVIEW-STRIP OK"), "artefacts publics contrôlés contre les ressources PREVIEW")
	var docs_root := ProjectSettings.globalize_path("res://").path_join("../../docs").simplify_path()
	var workflow := _read(docs_root.path_join("STORE_CAPTURE_WORKFLOW.md"))
	_check(workflow.contains("Ne jamais envoyer ces PNG à App Store Connect"), "répétitions explicitement non livrables")
	_check(workflow.contains("capture système de l’appareil"), "preuve physique finale exigée")
	_check(workflow.contains("**ni** `--capture-rehearsal` **ni** `--shot`"), "arguments PREVIEW interdits sur appareil")

	var hud := Hud3D.new()
	hud.touch_mode = true
	for size in [Vector2(440.0, 956.0), Vector2(956.0, 440.0), Vector2(1032.0, 1376.0), Vector2(1376.0, 1032.0)]:
		var viewport := Rect2(Vector2.ZERO, size)
		var buttons := [hud.editor_button_rect(size), hud.pause_button_rect(size), hud.boost_button_rect(size), hud.quit_button_rect(size)]
		for button in buttons:
			_check(viewport.encloses(button), "commande tactile bornée en %dx%d" % [int(size.x), int(size.y)])
		for left in range(buttons.size()):
			for right in range(left + 1, buttons.size()):
				_check(not buttons[left].intersects(buttons[right]), "commandes tactiles distinctes en %dx%d" % [int(size.x), int(size.y)])
		var score := hud.game_score_rect(size, 6)
		_check(viewport.encloses(score), "score borné en %dx%d" % [int(size.x), int(size.y)])
		_check(score.end.y <= hud.game_action_row_top(size) - 29.0, "score séparé des commandes en %dx%d" % [int(size.x), int(size.y)])
	hud.free()

	print("✅ STORE CAPTURE: 10 aperçus exacts + état isolé + HUD tactile séparé" if _ok else "❌ STORE CAPTURE")
	quit(0 if _ok else 1)
