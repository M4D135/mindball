## Contrat App Store local : URLs publiques, manifeste sans tracking et dossier
## de soumission présent. Les comptes/certificats Apple restent hors de ce test.
extends SceneTree

var _ok := true

func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  FAIL " + message)

func _read(path: String) -> String:
	var file := FileAccess.open(path, FileAccess.READ)
	if file == null:
		return ""
	var text := file.get_as_text()
	file.close()
	return text

func _initialize() -> void:
	var privacy := _read("res://web-extra/privacy.html")
	var support := _read("res://web-extra/support.html")
	var site := _read("res://web-extra/ricochey-site.js")
	var manifest := _read("res://build-ios/PrivacyInfo.xcprivacy")
	var docs_root := ProjectSettings.globalize_path("res://").path_join("../../docs").simplify_path()
	var dossier := _read(docs_root.path_join("APP_STORE_SUBMISSION.md"))
	var metadata_text := _read("res://release/app_store_metadata.json")
	var parsed_metadata: Variant = JSON.parse_string(metadata_text)
	var metadata: Dictionary = parsed_metadata if parsed_metadata is Dictionary else {}
	var build_script := _read("res://build-native.sh")
	var editor_source := _read("res://level_editor.gd")
	var telemetry_source := _read("res://platform/local_telemetry.gd")
	var episode_source := _read("res://core/episode_catalog.gd")
	var desktop_source := _read("res://platform/desktop_controls.gd")
	var main_source := _read("res://main3d.gd")
	var hud_source := _read("res://hud3d.gd")

	_check(privacy != "" and support != "" and dossier != "", "pages et dossier App Store presents")
	_check(privacy.contains("AUCUN TRACKING") and privacy.contains("NO TRACKING"), "politique bilingue sans tracking")
	_check(privacy.contains("Mesures de stage locales et volontaires") and privacy.contains("Optional local stage measurements"), "mesures locales expliquees dans les deux langues")
	_check(privacy.contains("désactivée par défaut") and privacy.contains("disabled by default"), "opt-in desactive par defaut")
	_check(privacy.contains("256 résumés") and privacy.contains("256 summaries"), "retention locale bornee")
	_check(privacy.contains("n’envoie rien automatiquement") and privacy.contains("never sends anything automatically"), "aucun envoi automatique")
	_check(privacy.contains("L’effacement exige une confirmation") and privacy.contains("clear everything after confirmation"), "effacement volontaire confirme")
	_check(privacy.contains("Game Center") and privacy.contains("StoreKit"), "services Apple expliques")
	_check(support.contains("support@ricochey.estrasse.fr"), "contact support public present")
	_check(site.contains("privacy.html") and site.contains("support.html"), "liens legaux accessibles depuis le site")
	_check(site.contains("Épisode 1") and site.contains("Épisode 2") and site.contains("Épisode 3") and site.contains("procédural"), "site aligne sur trois épisodes fixes et Infini procédural")
	_check(hud_source.contains('"EPISODE 1"') and hud_source.contains('"EPISODE 2"') and hud_source.contains('"EPISODE 3"') and hud_source.contains('"PROCEDURAL"'), "menu public épisodes complet")
	for obsolete in ["Official", "OFFICIAL", "IA 50", "AI 50", "MES LEVELS"]:
		_check(not site.contains(obsolete) and not metadata_text.contains(obsolete), "ancien nom public retiré : %s" % obsolete)
	_check(manifest.contains("<false/>") and manifest.contains("NSPrivacyTracking"), "tracking false dans le manifeste")
	_check(not manifest.contains("NSPrivacyCollectedDataTypes"), "aucune collecte declaree dans ce build")
	for token in ["DDA9.1", "C617.1", "35F9.1", "E174.1", "85F4.1"]:
		_check(manifest.contains(token), "raison API presente : %s" % token)
	_check(build_script.contains("validate_ios_privacy") and build_script.contains("cmp -s"), "manifest controle dans le build final")
	for forbidden in ["brisca.estrasse.fr", "/api/levels", "_share_pack", "_import_code", "HTTPRequest"]:
		_check(not editor_source.contains(forbidden), "partage réseau retire : %s" % forbidden)
	_check(editor_source.contains("_copy_clip") and editor_source.contains("_paste_clip") and editor_source.contains("Aucun serveur"), "partage hors-ligne conserve")
	_check(telemetry_source.contains("MAX_EVENTS := 256") and telemetry_source.contains("enabled\": false"), "contrat telemetry borne et opt-in")
	_check(telemetry_source.contains("record_stage_result") and telemetry_source.contains("export_json") and telemetry_source.contains("func clear"), "API locale exportable et effacable")
	_check(episode_source.contains("PACK_SIZE := 50") and episode_source.contains("generated_then_hand_tuned"), "packs épisodes 50 générés puis retouchés")
	_check(episode_source.contains('"episode2"') and episode_source.contains('"available": false') and episode_source.contains('"runtime_mode": ""'), "épisodes futurs non lançables")
	_check(desktop_source.contains("ADVANCE_KEY := KEY_Q") and desktop_source.contains("BOOST_KEY := KEY_S") and desktop_source.contains("LAYOUT_KEY := KEY_D"), "contrat desktop Q/S/D exact")
	_check(main_source.contains("DesktopControls.LAYOUT_KEY") and not main_source.contains("_just(KEY_D)"), "D réservé au changement de vue")
	_check(dossier.contains("https://ricochey.estrasse.fr/privacy.html") and dossier.contains("https://ricochey.estrasse.fr/support.html"), "URLs App Store exactes")
	_check(dossier.contains("NOM LEGAL A CONFIRMER") and dossier.contains("BOITE SUPPORT A ACTIVER"), "blocages juridiques non masques")
	_check(not metadata.is_empty(), "metadata JSON valide")
	var urls: Dictionary = metadata.get("urls", {})
	_check(String(urls.get("privacy", "")) == "https://ricochey.estrasse.fr/privacy.html", "URL privacy structuree")
	_check(String(urls.get("support", "")) == "https://ricochey.estrasse.fr/support.html", "URL support structuree")
	var localizations: Dictionary = metadata.get("localizations", {})
	for locale in ["fr-FR", "en-US"]:
		var localized: Dictionary = localizations.get(locale, {})
		_check(String(localized.get("name", "")).length() <= 30, "%s nom <= 30" % locale)
		_check(String(localized.get("subtitle", "")).length() <= 30, "%s sous-titre <= 30" % locale)
		_check(String(localized.get("promotional_text", "")).length() <= 170, "%s promo <= 170" % locale)
		_check(String(localized.get("description", "")).length() <= 4000, "%s description <= 4000" % locale)
		_check(String(localized.get("keywords", "")).to_utf8_buffer().size() <= 100, "%s mots-cles <= 100 octets" % locale)
	for raw_product in metadata.get("in_app_purchases", []):
		if raw_product is Dictionary:
			var product: Dictionary = raw_product
			for locale in ["fr-FR", "en-US"]:
				var localized_product: Dictionary = product.get(locale, {})
				_check(String(localized_product.get("display_name", "")).length() <= 30, "%s nom IAP <= 30" % locale)
				_check(String(localized_product.get("description", "")).length() <= 45, "%s description IAP <= 45" % locale)
	var review_notes := String(metadata.get("review_notes", ""))
	_check(review_notes.contains("no ads, third-party or remote analytics") and review_notes.contains("disabled by default"), "notes de revue cohérentes avec les mesures locales")
	_check(review_notes.contains("EPISODE 2") and review_notes.contains("BIENTOT"), "reviewer prévenu des packs futurs")

	if _ok:
		print("✅ APP STORE READINESS: privacy + support + metadata + TestFlight")
	else:
		printerr("❌ APP STORE READINESS")
	quit(0 if _ok else 1)
