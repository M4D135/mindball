## Contrat des exports : cinq cibles commerciales sans Admin et trois variantes
## développeur séparées, avec identité App Store stable pour le public.
extends SceneTree

var _ok := true
var _cfg := ConfigFile.new()

func _fail(message: String) -> void:
	_ok = false
	printerr("  ✗ %s" % message)

func _check(condition: bool, message: String) -> void:
	if not condition:
		_fail(message)

func _value(section: String, key: String, fallback: Variant = null) -> Variant:
	return _cfg.get_value(section, key, fallback)

func _initialize() -> void:
	var err := _cfg.load("res://export_presets.cfg")
	_check(err == OK, "export_presets.cfg doit être lisible")
	if err != OK:
		_finish()
		return

	var expected := [
		["Linux", "Linux", "build/ricochey.x86_64"],
		["Web", "Web", "build-web/index.html"],
		["iOS", "iOS", "build-ios/Ricochey.xcodeproj"],
		["macOS", "macOS", "build-macos/Ricochey.app"],
		["Windows", "Windows Desktop", "build/windows/Ricochey.exe"],
	]
	for index in range(expected.size()):
		var section := "preset.%d" % index
		var row: Array = expected[index]
		_check(_cfg.has_section(section), "%s présent" % section)
		_check(str(_value(section, "name")) == row[0], "%s nom %s" % [section, row[0]])
		_check(str(_value(section, "platform")) == row[1], "%s plateforme %s" % [section, row[1]])
		_check(str(_value(section, "export_path")) == row[2], "%s chemin stable" % row[0])
		_check(int(_value(section, "script_export_mode", -1)) == 2, "%s compile les scripts" % row[0])
		var excluded := str(_value(section, "exclude_filter"))
		_check(excluded.contains("tests/*"), "%s exclut les tests" % row[0])
		_check(excluded.contains("build-ios/**"), "%s exclut les sorties natives" % row[0])
		_check(excluded.contains("build-ios-admin/**"), "%s exclut la sortie iOS Admin" % row[0])
		_check(excluded.contains("build-macos-admin/**"), "%s exclut la sortie macOS Admin" % row[0])
		_check(excluded.contains("build-store-previews/**"), "%s exclut les répétitions boutique" % row[0])
		_check(excluded.contains("assets/appstore/store_capture_plan.tsv"), "%s exclut le plan de capture interne" % row[0])
		_check(excluded.contains("qa/*") and excluded.contains("qa/**"), "%s exclut la matrice QA appareil" % row[0])
		_check(excluded.contains("ios-device-qa.sh"), "%s exclut le pipeline QA appareil" % row[0])
		_check(excluded.contains("admin_panel.gd"), "%s exclut physiquement le panneau admin" % row[0])
		_check(excluded.contains("platform/admin_access.gd"), "%s exclut physiquement le hash admin" % row[0])

	var web_admin := "preset.5"
	_check(_cfg.has_section(web_admin), "preset Web Admin présent")
	_check(str(_value(web_admin, "name")) == "Web Admin", "nom Web Admin stable")
	_check(str(_value(web_admin, "platform")) == "Web", "Web Admin utilise le moteur Web")
	_check(str(_value(web_admin, "export_path")) == "build-web-admin/index.html", "Web Admin reste hors du build public")
	_check(str(_value(web_admin, "custom_features")) == "admin_tools", "feature admin_tools réservée au preset développeur")
	var admin_excluded := str(_value(web_admin, "exclude_filter"))
	_check(not admin_excluded.contains("admin_panel.gd"), "Web Admin embarque son panneau")
	_check(not admin_excluded.contains("platform/admin_access.gd"), "Web Admin embarque son garde d’accès")
	_check(admin_excluded.contains("build-store-previews/**") and admin_excluded.contains("store_capture_plan.tsv"), "Web Admin n'embarque pas les répétitions boutique")
	_check(admin_excluded.contains("qa/*") and admin_excluded.contains("qa/**"), "Web Admin n'embarque pas la matrice QA appareil")
	_check(admin_excluded.contains("ios-device-qa.sh"), "Web Admin n'embarque pas le pipeline QA appareil")
	_check(admin_excluded.contains("build-ios-admin/**") and admin_excluded.contains("build-macos-admin/**"), "Web Admin exclut les sorties Admin natives")

	var native_admin_expected := [
		["preset.6", "macOS Admin", "macOS", "build-macos-admin/RicocheyAdmin.app"],
		["preset.7", "iOS Admin", "iOS", "build-ios-admin/RicocheyAdmin.xcodeproj"],
	]
	for row in native_admin_expected:
		var section := str(row[0])
		var label := str(row[1])
		_check(_cfg.has_section(section), "%s présent" % label)
		_check(str(_value(section, "name")) == label, "%s nom stable" % label)
		_check(str(_value(section, "platform")) == str(row[2]), "%s plateforme native exacte" % label)
		_check(str(_value(section, "export_path")) == str(row[3]), "%s reste hors du build public" % label)
		_check(str(_value(section, "custom_features")) == "admin_tools", "%s porte la feature développeur" % label)
		_check(int(_value(section, "script_export_mode", -1)) == 2, "%s compile les scripts" % label)
		var excluded := str(_value(section, "exclude_filter"))
		_check(not excluded.contains("admin_panel.gd"), "%s embarque son panneau" % label)
		_check(not excluded.contains("platform/admin_access.gd"), "%s embarque son garde d'accès" % label)
		_check(excluded.contains("qa/*") and excluded.contains("qa/**"), "%s exclut les ressources QA" % label)
		_check(excluded.contains("build-ios-admin/**") and excluded.contains("build-macos-admin/**"), "%s exclut les artefacts récursifs" % label)

	var ios := "preset.2.options"
	_check(str(_value(ios, "application/app_store_team_id")) == "GNXSSCX5F5", "iOS utilise la Team ID du certificat Apple")
	_check(str(_value(ios, "application/bundle_identifier")) == "com.m4d135.ricochey", "bundle iOS stable")
	_check(str(_value(ios, "application/min_ios_version")) == "16.0", "iOS minimum 16")
	_check(int(_value(ios, "application/export_method_release", -1)) == 0, "Release iOS cible l'App Store")
	_check(bool(_value(ios, "application/export_project_only", false)), "iOS exporte un projet Xcode reproductible")
	_check(bool(_value(ios, "application/delete_old_export_files_unconditionally", false)), "iOS remplace les anciens exports")
	_check(int(_value(ios, "application/targeted_device_family", -1)) == 2, "iOS cible iPhone et iPad")
	_check(str(_value(ios, "application/code_sign_identity_release")) == "Apple Distribution", "identité Release iOS explicite")
	_check(bool(_value(ios, "capabilities/performance_a12", false)), "iOS annonce le socle A12")
	_check(bool(_value(ios, "entitlements/game_center", false)), "entitlement Game Center actif")
	_check(bool(_value(ios, "architectures/arm64", false)), "iOS exporte arm64")
	_check(not bool(_value(ios, "modules/camera", true)), "module caméra iOS désactivé")
	_check(bool(_value(ios, "plugins/godot-storekit2", false)), "plugin StoreKit 2 active dans l'export iOS")
	_check(bool(_value(ios, "plugins/GameCenter", false)), "plugin Game Center active dans l'export iOS")
	_check(not bool(_value(ios, "privacy/tracking_enabled", true)), "tracking iOS explicitement desactive")
	_check(int(_value(ios, "privacy/file_timestamp_access_reasons", 0)) == 3, "raisons timestamp Godot verrouillees")
	_check(int(_value(ios, "privacy/system_boot_time_access_reasons", 0)) == 1, "raison horloge Godot verrouillee")
	_check(int(_value(ios, "privacy/disk_space_access_reasons", 0)) == 3, "raisons espace disque Godot verrouillees")
	for data_type in ["gameplay_content", "user_id", "purchase_history", "product_interaction", "crash_data", "performance_data"]:
		_check(not bool(_value(ios, "privacy/collected_data/%s/collected" % data_type, true)), "collecte desactivee : %s" % data_type)
	for key in [
		"privacy/camera_usage_description",
		"privacy/microphone_usage_description",
		"privacy/photolibrary_usage_description",
		"privacy/photos_library_usage_description",
	]:
		_check(not _cfg.has_section_key(ios, key), "permission inutile absente : %s" % key)

	var macos := "preset.3.options"
	_check(str(_value(macos, "binary_format/architecture")) == "universal", "macOS est universel arm64+x86_64")
	_check(str(_value(macos, "application/bundle_identifier")) == "com.m4d135.ricochey", "bundle macOS commun")

	var macos_admin := "preset.6.options"
	_check(str(_value(macos_admin, "binary_format/architecture")) == "universal", "macOS Admin est universel arm64+x86_64")
	_check(str(_value(macos_admin, "application/bundle_identifier")) == "com.m4d135.ricochey.admin", "bundle macOS Admin isolé")

	var ios_admin := "preset.7.options"
	_check(str(_value(ios_admin, "application/app_store_team_id")) == "GNXSSCX5F5", "iOS Admin utilise la Team ID du certificat Apple")
	_check(str(_value(ios_admin, "application/bundle_identifier")) == "com.m4d135.ricochey.admin", "bundle iOS Admin isolé")
	_check(str(_value(ios_admin, "application/min_ios_version")) == "16.0", "iOS Admin conserve le minimum iOS 16")
	_check(bool(_value(ios_admin, "application/export_project_only", false)), "iOS Admin exporte un projet Xcode")
	_check(not bool(_value(ios_admin, "entitlements/game_center", true)), "iOS Admin local ne demande pas Game Center")
	_check(not bool(_value(ios_admin, "plugins/godot-storekit2", true)) and not bool(_value(ios_admin, "plugins/GameCenter", true)), "iOS Admin local reste signable par une Personal Team")

	var windows := "preset.4.options"
	_check(not bool(_value(windows, "binary_format/embed_pck", true)), "Windows garde un PCK séparé pour la signature")
	_check(str(_value(windows, "binary_format/architecture")) == "x86_64", "Windows cible x86_64")
	_check(not bool(_value(windows, "codesign/enable", true)), "signature Windows reste explicite hors dépôt")

	var linux := "preset.0.options"
	_check(str(_value(linux, "binary_format/architecture")) == "x86_64", "Linux cible x86_64")

	var icon_texture := load("res://icon.png") as Texture2D
	_check(icon_texture != null, "icône principale importée")
	if icon_texture != null:
		var icon := icon_texture.get_image()
		_check(icon.get_width() == 1024 and icon.get_height() == 1024, "icône Store 1024 × 1024")
		_check(icon.detect_alpha() == Image.ALPHA_NONE, "icône Store sans transparence")

	var plugin_root := "res://ios/plugins/godot-storekit2/"
	var plugin_config := ConfigFile.new()
	_check(plugin_config.load(plugin_root + "godot-storekit2.gdip") == OK, "configuration StoreKit 2 lisible")
	_check(str(plugin_config.get_value("config", "name", "")) == "godot-storekit2", "nom plugin StoreKit stable")
	_check(bool(plugin_config.get_value("config", "use_swift_runtime", false)), "runtime Swift StoreKit inclus")
	var systems: Variant = plugin_config.get_value("dependencies", "system", PackedStringArray())
	var has_storekit := (systems as PackedStringArray).has("StoreKit.framework") if systems is PackedStringArray else (systems as Array).has("StoreKit.framework") if systems is Array else false
	_check(has_storekit, "framework StoreKit lie")
	var debug_lib := plugin_root + "godot-storekit2.debug.xcframework/ios-arm64/libgodot-storekit2.a"
	var release_lib := plugin_root + "godot-storekit2.release.xcframework/ios-arm64/libgodot-storekit2.a"
	_check(FileAccess.get_sha256(debug_lib) == "16c19ccaf42435daafca955d01733065f518b745b26eee509e626a2264c92f5a", "binaire StoreKit debug 4.7 verifie")
	_check(FileAccess.get_sha256(release_lib) == "90c26ddd4965fe078ee45d79b1746c68b1fd186d4e0df553b43748108c9f508d", "binaire StoreKit release 4.7 verifie")

	var gamecenter_root := "res://ios/plugins/gamecenter/"
	var gamecenter_config := ConfigFile.new()
	_check(gamecenter_config.load(gamecenter_root + "gamecenter.gdip") == OK, "configuration Game Center lisible")
	_check(str(gamecenter_config.get_value("config", "name", "")) == "GameCenter", "nom plugin Game Center stable")
	var gamecenter_systems: Variant = gamecenter_config.get_value("dependencies", "system", PackedStringArray())
	var has_gamekit := (gamecenter_systems as PackedStringArray).has("GameKit.framework") if gamecenter_systems is PackedStringArray else (gamecenter_systems as Array).has("GameKit.framework") if gamecenter_systems is Array else false
	_check(has_gamekit, "framework GameKit lie")
	var capabilities: Variant = gamecenter_config.get_value("dependencies", "capabilities", PackedStringArray())
	var has_gamekit_capability := (capabilities as PackedStringArray).has("gamekit") if capabilities is PackedStringArray else (capabilities as Array).has("gamekit") if capabilities is Array else false
	_check(has_gamekit_capability, "capability Game Center declaree")
	var gamecenter_debug := gamecenter_root + "gamecenter.debug.xcframework/ios-arm64/libgamecenter.arm64-ios.release_debug.a"
	var gamecenter_release := gamecenter_root + "gamecenter.release.xcframework/ios-arm64/libgamecenter.arm64-ios.release.a"
	_check(FileAccess.get_sha256(gamecenter_debug) == "414807b5548387fbc8463e57525fdb1d97eb21cdc1cd055af92a28de48b45ce4", "binaire Game Center debug 4.7 verifie")
	_check(FileAccess.get_sha256(gamecenter_release) == "e46e373e274497a9c0a9def3b9e3bab1857da7997706c360794537fb4f573812", "binaire Game Center release 4.7 verifie")

	_finish()

func _finish() -> void:
	if _ok:
		print("✅ EXPORT PRESETS OK (5 publics sans admin + Web/macOS/iOS Admin séparés)")
	else:
		printerr("❌ EXPORT PRESETS NATIFS FAIL")
	quit(0 if _ok else 1)
