## Contrat QA desktop : libellé de build sûr, scénario Linux rejouable,
## matrice honnête et exclusion physique des ressources internes.
extends SceneTree

const Hud3D := preload("res://hud3d.gd")
const Main3D := preload("res://main3d.gd")
const MATRIX_PATH := "res://qa/desktop_native_matrix.tsv"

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
	var content := file.get_as_text()
	file.close()
	return content


func _initialize() -> void:
	_test_version_geometry()
	_test_windowed_launch_contract()
	_test_native_matrix()
	_test_linux_smoke_contract()
	_test_macos_capture_contract()
	_test_documented_evidence()
	print("✅ DESKTOP NATIVE QA: HUD sûr + Linux rejouable + captures macOS" if _ok else "❌ DESKTOP NATIVE QA")
	quit(0 if _ok else 1)


func _test_windowed_launch_contract() -> void:
	var main := Main3D.new()
	_check(main.windowed_launch_requested(["--windowed"], []), "argument utilisateur windowed reconnu")
	_check(main.windowed_launch_requested([], ["--windowed", "--resolution", "1280x720"]), "argument moteur windowed reconnu sur macOS")
	_check(not main.windowed_launch_requested(["--no-attract"], ["--verbose"]), "plein écran conservé sans demande windowed")
	main.free()


func _test_version_geometry() -> void:
	_check(Hud3D.VERSION == "BUILD 147", "libellé public court et versionné")
	var source := _read("res://hud3d.gd")
	_check(not source.contains("web sprint"), "aucun nom de sprint interne au titre")
	var hud := Hud3D.new()
	hud.resume_available = true
	var visible_count := 0
	for size in [Vector2(1280.0, 720.0), Vector2(800.0, 600.0), Vector2(720.0, 1280.0), Vector2(2560.0, 1080.0)]:
		var layout := hud.title_version_layout(size)
		if not bool(layout.get("visible", false)):
			continue
		visible_count += 1
		var label: Rect2 = layout.get("rect", Rect2())
		var viewport := Rect2(Vector2.ZERO, size)
		_check(label.size.x > 0.0 and label.size.y > 0.0, "build visible avec une géométrie non vide")
		_check(viewport.encloses(label), "build borné en %dx%d" % [int(size.x), int(size.y)])
		var controls := [
			hud.title_play_button_rect(size),
			hud.title_new_button_rect(size),
			hud.title_tutorial_button_rect(size),
			hud.title_map_button_rect(size),
			hud.title_editor_button_rect(size),
			hud.title_options_button_rect(size),
		]
		for control in controls:
			if control.size.x > 0.0 and control.size.y > 0.0:
				_check(not label.intersects(control), "build séparé des boutons en %dx%d" % [int(size.x), int(size.y)])
	_check(visible_count >= 2, "libellé conservé sur les formats assez hauts")
	hud.free()


func _test_native_matrix() -> void:
	var matrix := _read(MATRIX_PATH)
	var lines := matrix.split("\n", true)
	_check(lines.size() > 1, "matrice desktop non vide")
	if lines.size() > 0:
		_check(String(lines[0]).trim_suffix("\r") == "id\tplatform\tpriority\tarea\tscenario\texpected\tstatus\tevidence\tnotes", "en-tête desktop stable")
	var counts := {"linux": 0, "windows": 0, "macos": 0}
	var ids := {}
	var rows := 0
	for index in range(1, lines.size()):
		var line := String(lines[index]).trim_suffix("\r")
		if line == "":
			continue
		var columns := line.split("\t", true)
		_check(columns.size() == 9, "ligne desktop %d à neuf colonnes" % (index + 1))
		if columns.size() != 9:
			continue
		var case_id := String(columns[0])
		var platform := String(columns[1])
		_check(not ids.has(case_id), "identifiant desktop unique : %s" % case_id)
		ids[case_id] = true
		_check(counts.has(platform), "plateforme native autorisée : %s" % platform)
		if counts.has(platform):
			counts[platform] = int(counts[platform]) + 1
		_check(String(columns[2]) in ["P0", "P1"], "priorité desktop explicite : %s" % case_id)
		_check(String(columns[4]) != "" and String(columns[5]) != "", "scénario desktop renseigné : %s" % case_id)
		_check(String(columns[6]) == "TODO" and String(columns[7]) == "PENDING", "template desktop sans faux PASS : %s" % case_id)
		rows += 1
	_check(rows == 21, "21 cas Linux, Windows et macOS")
	for platform in counts:
		_check(int(counts[platform]) == 7, "sept cas pour %s" % platform)
	for required_id in ["LNX-002", "LNX-004", "WIN-001", "WIN-006", "MAC-002", "MAC-007"]:
		_check(ids.has(required_id), "cas desktop critique présent : %s" % required_id)


func _test_linux_smoke_contract() -> void:
	var script := _read("res://qa/linux_native_smoke.sh")
	for token in [
		"xvfb-run -a",
		"XDG_DATA_HOME",
		"</dev/null",
		"ffmpeg -nostdin",
		"--log-file",
		"xdotool windowfocus --sync",
		"xdotool keydown \"$1\"",
		"xdotool keyup \"$1\"",
		"press_key d",
		"press_key 1",
		"ensure_metric_key launches 1 space",
		"press_key q",
		"ensure_metric_key boosts 1 s",
		"press_key p",
		"ensure_metric_key runs 2 c",
		"layout_override == $layout",
		"first_minute.launches",
		"first_minute.boosts",
		".status == \"active\"",
		"--no-attract",
		"grep -q '^ERROR:'",
		"DESKTOP_NATIVE_QA_OK",
	]:
		_check(script.contains(token), "smoke Linux contient %s" % token)
	_check(not script.contains("--clearmodifiers"), "frappes X11 simples après focus vérifié")
	for forbidden in ["david-pc", "/home/david", "id_ed25519", "kbza"]:
		_check(not script.to_lower().contains(forbidden), "smoke Linux sans cible personnelle : %s" % forbidden)
	var verifier := _read("res://verify-admin-artifact.sh")
	_check(verifier.contains("desktop_native_matrix\\.tsv") and verifier.contains("linux_native_smoke\\.sh") and verifier.contains("DESKTOP-QA-STRIP OK"), "ressources desktop absentes des paquets publics")
	var presets := _read("res://export_presets.cfg")
	_check(presets.count("qa/*,qa/**") == 8, "huit presets excluent tout le dossier QA")


func _test_macos_capture_contract() -> void:
	var script := _read("res://qa/macos_native_capture.sh")
	for token in [
		"CFFIXED_USER_HOME",
		"--windowed --resolution",
		"--shot --title",
		"800x600 720x1280 1280x720 2560x1080",
		"lipo \"$BINARY\" -verify_arch arm64 x86_64",
		"Metal [0-9].*Using Device",
		"pixelWidth",
		"pixelHeight",
		"scale_x == scale_y",
		"(SCRIPT )?ERROR:",
		"MACOS_NATIVE_CAPTURE_OK",
	]:
		_check(script.contains(token), "capture macOS contient %s" % token)
	for forbidden in ["/Users/david", "Desktop/RICOCHEY", "id_ed25519", "kbza"]:
		_check(not script.to_lower().contains(forbidden.to_lower()), "capture macOS sans cible personnelle : %s" % forbidden)
	var verifier := _read("res://verify-admin-artifact.sh")
	_check(verifier.contains("macos_native_capture\\.sh"), "capture macOS absente des paquets publics")


func _test_documented_evidence() -> void:
	var docs_root := ProjectSettings.globalize_path("res://").path_join("../../docs").simplify_path()
	var workflow := _read(docs_root.path_join("DESKTOP_NATIVE_QA.md"))
	_check(workflow.contains("Linux natif : PASS") and workflow.contains("NVIDIA GeForce RTX 5090"), "preuve Linux native consignée")
	_check(workflow.contains("Wine 9.0") and workflow.contains("ne valide ni n’invalide Windows natif"), "échec Wine correctement borné")
	_check(workflow.contains("Windows natif : NON VALIDÉ") and workflow.contains("Clavier macOS : NON VALIDÉ"), "limites natives non survendues")
	_check(workflow.contains("Apple M5") and workflow.contains("def51877faaf8d9f99e0f3249bf8140b73d65ebaa9738bb6e31ef8f9cdd09c05"), "preuve macOS native consignée")
	_check(workflow.contains("HOME/XDG isolés") and workflow.contains("même `run_id`"), "isolation et reprise documentées")
