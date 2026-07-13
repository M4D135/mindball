extends SceneTree

const AdminAccess := preload("res://platform/admin_access.gd")
const AdminPanel := preload("res://admin_panel.gd")
const Progression := preload("res://core/progression.gd")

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
	_check(AdminAccess.runtime_allowed(false, true, true, true), "Web Admin localhost explicite autorisé")
	_check(not AdminAccess.runtime_allowed(false, true, true, false), "Web public refuse même localhost")
	_check(not AdminAccess.runtime_allowed(false, true, false, true), "Web Admin sans requête locale refusé")

	var player_profile := Progression.default_profile()
	var admin_profile := AdminAccess.session_profile(player_profile, 50)
	_check(int(player_profile["bestCompletedStage"]) == 0, "profil joueur source jamais muté")
	_check(int(admin_profile["bestCompletedStage"]) == 50, "les 50 stages sont ouverts en mémoire")
	_check((admin_profile["ownedBall"] as Array).size() == Progression.BALL_SKINS.size(), "toutes les billes sont accessibles")
	_check((admin_profile["ownedPaddle"] as Array).size() == Progression.PADDLE_SKINS.size(), "toutes les raquettes sont accessibles")
	_check((admin_profile["achievements"] as Array).size() == Progression.ACHIEVEMENT_DEFS.size(), "tous les succès sont visibles pendant la session")

	var panel = AdminPanel.new()
	root.add_child(panel)
	_check(not panel.visible, "panneau fermé au démarrage")
	panel.open()
	_check(panel.visible, "panneau ouvrable en runtime autorisé")
	panel.unlock()
	_check(panel.infinite_lives_enabled() and panel.god_mode_enabled(), "God Mode proposé par défaut")
	panel.lock_and_close()
	_check(not panel.visible, "panneau reverrouillé à la sortie")
	panel.queue_free()

	var main_source := _read("res://main3d.gd")
	_check(main_source.contains("_web_local_store_flag(\"admin\")"), "accès Web borné au garde localhost")
	_check(main_source.contains("ResourceLoader.exists(ADMIN_ACCESS_PATH)"), "ressources admin chargées seulement si empaquetées")
	_check(main_source.contains("runtime_allowed(OS.is_debug_build(), web_runtime, local_web_request, admin_feature)"), "garde feature/localhost appliqué avant instanciation")
	_check(not main_source.contains("preload(\"res://admin_panel.gd\")"), "aucune dépendance forte ne réinjecte le panneau public")
	_check(main_source.contains("not _adminActive"), "session admin exclue de la progression et de la monétisation")
	_check(main_source.contains("_hud.admin_available = _adminPanel != null"), "bouton Options exposé seulement si le panneau existe")
	_check(main_source.contains("\"admin_options\"") and main_source.contains("_adminPanel.open()"), "Options ouvre le panneau Admin")
	_check(main_source.contains("session_profile(profile"), "droits complets appliqués dans une copie volatile")
	_check(main_source.contains("_adminSavedProfile") and main_source.contains("profile = _adminSavedProfile.duplicate(true)"), "profil exact restauré à la sortie")
	_check(not main_source.contains(DEV_CODE), "code en clair absent du runtime")

	for public_path in [
		"res://web-extra/ricochey-site.js",
		"res://web-extra/support.html",
		"res://web-extra/privacy.html",
	]:
		_check(not _read(public_path).contains(DEV_CODE), "code absent de %s" % public_path)

	var verifier := _read("res://verify-admin-artifact.sh")
	_check(verifier.contains("ADMIN-STRIP OK public"), "verdict de retrait public automatisé")
	_check(verifier.contains("ADMIN-INCLUDE OK développeur"), "verdict d'inclusion développeur automatisé")
	_check(verifier.contains("admin_panel") and verifier.contains("admin_access"), "les deux ressources sensibles sont inspectées")

	var native_build := _read("res://build-native.sh")
	_check(native_build.count("verify_public_artifact") == 5, "les quatre exports natifs passent le contrôle de retrait")
	_check(native_build.contains('Contents/Resources/Ricochey.pck') and native_build.contains('verify_public_artifact "$pck"'), "macOS public inspecte le vrai PCK")
	var web_deploy := _read("res://deploy-to-vps.sh")
	_check(web_deploy.contains("verify-admin-artifact.sh\" public"), "le déploiement Web refuse un paquet admin")
	var admin_build := _read("res://build-web-admin.sh")
	_check(admin_build.contains("--export-release \"Web Admin\""), "la maquette admin utilise son preset dédié")
	_check(admin_build.contains("verify-admin-artifact.sh\" admin"), "la maquette admin exige ses outils")
	var native_admin_build := _read("res://build-native-admin.sh")
	_check(native_admin_build.contains('export_debug "macOS Admin"') and native_admin_build.contains('export_debug "iOS Admin"'), "macOS et iOS Admin utilisent leurs presets dédiés")
	_check(native_admin_build.contains('--export-debug "$preset"') and not native_admin_build.contains("--export-release"), "les variantes Admin natives sont toujours Debug")
	_check(native_admin_build.contains('verify-admin-artifact.sh\" admin'), "les variantes Admin natives exigent les deux ressources sensibles")
	_check(native_admin_build.contains("-configuration Debug") and native_admin_build.contains("com.m4d135.ricochey.admin"), "iOS Admin compile en Debug sous un bundle isolé")

	print("✅ ADMIN: Web/macOS/iOS Debug séparés, accès total volatile et retrait public" if _ok else "❌ ADMIN")
	quit(0 if _ok else 1)
