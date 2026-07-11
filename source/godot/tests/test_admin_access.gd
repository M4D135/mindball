extends SceneTree

const AdminAccess := preload("res://platform/admin_access.gd")
const AdminPanel := preload("res://admin_panel.gd")

const DEV_CODE := "RICO-ADMIN-81"

var _ok := true


func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  ❌ " + message)


func _read(path: String) -> String:
	var file := FileAccess.open(path, FileAccess.READ)
	_check(file != null, "%s lisible" % path)
	if file == null:
		return ""
	var text := file.get_as_text()
	file.close()
	return text


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	_check(AdminAccess.validate_code(DEV_CODE), "code développeur accepté")
	_check(AdminAccess.validate_code("  rico-admin-81  "), "code normalisé sans ambiguïté")
	_check(not AdminAccess.validate_code("RICO-ADMIN-82"), "mauvais code refusé")
	_check(not AdminAccess.validate_code(""), "code vide refusé")

	_check(AdminAccess.runtime_allowed(true, false, false), "build natif debug autorisé")
	_check(not AdminAccess.runtime_allowed(false, false, false), "build natif public refusé")
	_check(AdminAccess.runtime_allowed(false, true, true), "Web localhost explicite autorisé")
	_check(not AdminAccess.runtime_allowed(false, true, false), "Web sans requête locale refusé")

	var panel = AdminPanel.new()
	root.add_child(panel)
	_check(not panel.visible, "panneau fermé au démarrage")
	panel.open()
	_check(panel.visible, "panneau ouvrable en runtime autorisé")
	panel.unlock()
	_check(panel.infinite_lives_enabled(), "vies infinies proposées par défaut")
	panel.lock_and_close()
	_check(not panel.visible, "panneau reverrouillé à la sortie")
	panel.queue_free()

	var main_source := _read("res://main3d.gd")
	_check(main_source.contains("_web_local_store_flag(\"admin\")"), "accès Web borné au garde localhost")
	_check(main_source.contains("runtime_allowed(OS.is_debug_build(), OS.has_feature(\"web\"), local_web_request)"), "garde release appliqué avant instanciation")
	_check(main_source.contains("not _adminActive"), "session admin exclue de la progression et de la monétisation")
	_check(not main_source.contains(DEV_CODE), "code en clair absent du runtime")

	for public_path in [
		"res://web-extra/ricochey-site.js",
		"res://web-extra/support.html",
		"res://web-extra/privacy.html",
	]:
		_check(not _read(public_path).contains(DEV_CODE), "code absent de %s" % public_path)

	print("✅ ADMIN: code hashé, localhost/debug uniquement, panneau test non persistant" if _ok else "❌ ADMIN")
	quit(0 if _ok else 1)
