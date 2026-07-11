## Mesures locales : opt-in, minimisation, FIFO, persistance et effacement.
extends SceneTree

const LocalTelemetry := preload("res://platform/local_telemetry.gd")
const TEST_PATH := "user://test_ricochey_local_telemetry.json"

var _ok := true


func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  FAIL " + message)


func _new_telemetry() -> LocalTelemetry:
	return LocalTelemetry.new(TEST_PATH)


func _clean() -> void:
	for candidate in [TEST_PATH, TEST_PATH + ".tmp", TEST_PATH + ".bak"]:
		if FileAccess.file_exists(candidate):
			DirAccess.remove_absolute(candidate)


func _event(overrides := {}) -> Dictionary:
	var value := {
		"mode": "episode1",
		"stage": 3,
		"difficulty": 1,
		"outcome": "cleared",
		"duration_ms": 12000,
		"hits": 42,
		"perfects": 7,
		"deaths": 0,
		"boosts": 5,
	}
	value.merge(overrides, true)
	return value


func _initialize() -> void:
	_clean()
	_test_default_and_no_boot_write()
	_test_explicit_opt_in()
	_test_whitelist_and_bounds()
	_test_fifo_and_unknown_version()
	_test_terminal_outcomes()
	_test_roundtrip_and_first_backup()
	_test_clear_and_export()
	_clean()
	print("✅ LOCAL TELEMETRY: opt-in + minimisation + FIFO + backup" if _ok else "❌ LOCAL TELEMETRY")
	quit(0 if _ok else 1)


func _test_default_and_no_boot_write() -> void:
	var telemetry := _new_telemetry()
	_check(not telemetry.is_enabled(), "désactivée avant chargement")
	_check(int(telemetry.snapshot().get("v", 0)) == LocalTelemetry.VERSION, "schéma présent dès new()")
	telemetry.load()
	_check(not telemetry.is_enabled(), "fichier absent reste désactivé")
	_check(telemetry.event_count() == 0, "fichier absent reste vide")
	_check(not FileAccess.file_exists(TEST_PATH), "load absent n'écrit aucun fichier")
	_check(not telemetry.record_stage_result(_event()), "événement refusé sans opt-in")
	_check(not FileAccess.file_exists(TEST_PATH), "record refusé n'écrit aucun fichier")


func _test_explicit_opt_in() -> void:
	var telemetry := _new_telemetry()
	_check(telemetry.set_enabled(true), "activation explicite change l'état")
	_check(not telemetry.set_enabled(true), "activation répétée est un no-op")
	_check(telemetry.record_stage_result(_event()), "résumé accepté après opt-in")
	_check(telemetry.event_count() == 1, "un résumé mémorisé")
	_check(telemetry.set_enabled(false), "désactivation explicite")
	_check(not telemetry.record_stage_result(_event()), "désactivation stoppe la collecte")
	_check(telemetry.event_count() == 1, "désactiver conserve l'historique")


func _test_whitelist_and_bounds() -> void:
	var telemetry := _new_telemetry()
	telemetry.set_enabled(true)
	_check(not telemetry.record_stage_result(_event({"mode": "secret"})), "mode inconnu rejeté")
	_check(not telemetry.record_stage_result(_event({"outcome": "timeout"})), "résultat inconnu rejeté")
	_check(telemetry.record_stage_result(_event({
		"stage": 5000,
		"difficulty": 99,
		"duration_ms": 9999999,
		"hits": 50000,
		"perfects": -2,
		"deaths": -1,
		"boosts": 50000,
		"device_id": "interdit",
		"score": 999999,
	})), "événement valide normalisé")
	var events: Array = telemetry.snapshot().get("events", [])
	var saved: Dictionary = events[0]
	_check(String(saved.get("mode", "")) == "episode1", "mode public Épisode 1")
	_check(int(saved.get("stage", 0)) == 999, "stage borné")
	_check(int(saved.get("difficulty", 0)) == 2, "difficulté bornée")
	_check(int(saved.get("duration_ms", 0)) == 600000, "durée bornée")
	_check(int(saved.get("hits", 0)) == 9999 and int(saved.get("boosts", 0)) == 9999, "compteurs hauts bornés")
	_check(int(saved.get("perfects", -1)) == 0 and int(saved.get("deaths", -1)) == 0, "compteurs bas bornés")
	_check(not saved.has("device_id") and not saved.has("score"), "clés inconnues supprimées")
	var migrated := telemetry.normalize({"v": 1, "enabled": true, "events": [_event({"type": "stage_result", "mode": "generated"})]})
	var migrated_events: Array = migrated.get("events", [])
	_check(migrated_events.size() == 1 and String((migrated_events[0] as Dictionary).get("mode", "")) == "episode1", "ancien mode migré sans fuite publique")


func _test_fifo_and_unknown_version() -> void:
	var telemetry := _new_telemetry()
	telemetry.set_enabled(true)
	for i in range(300):
		telemetry.record_stage_result(_event({"stage": i + 1}))
	var events: Array = telemetry.snapshot().get("events", [])
	_check(events.size() == LocalTelemetry.MAX_EVENTS, "FIFO limité à 256")
	_check(int((events[0] as Dictionary).get("stage", 0)) == 45, "FIFO conserve les 256 plus récents")
	var oversized: Array = []
	for i in range(300):
		oversized.append(_event({"type": "stage_result", "stage": i + 1}))
	var normalized := telemetry.normalize({"v": 1, "enabled": true, "events": oversized})
	_check((normalized.get("events", []) as Array).size() == LocalTelemetry.MAX_EVENTS, "lecture normalisée également bornée")
	var future := telemetry.normalize({"v": 99, "enabled": true, "events": oversized})
	_check(not bool(future.get("enabled", true)) and (future.get("events", []) as Array).is_empty(), "version inconnue échoue fermée")


func _test_terminal_outcomes() -> void:
	_check(LocalTelemetry.terminal_outcome("playing", "gameover") == "gameover", "gameover terminal enregistré")
	_check(LocalTelemetry.terminal_outcome("playing", "title") == "quit", "sortie en jeu enregistrée")
	_check(LocalTelemetry.terminal_outcome("paused", "title") == "quit", "sortie en pause enregistrée")
	_check(LocalTelemetry.terminal_outcome("playing", "ready") == "", "perte de vie vers ready jamais comptée comme abandon")
	_check(LocalTelemetry.terminal_outcome("win", "title") == "", "retour au titre après victoire non dupliqué")


func _test_roundtrip_and_first_backup() -> void:
	_clean()
	var telemetry := _new_telemetry()
	telemetry.set_enabled(true)
	telemetry.record_stage_result(_event())
	_check(telemetry.save(), "première sauvegarde atomique")
	_check(FileAccess.file_exists(TEST_PATH), "principal créé")
	_check(FileAccess.file_exists(TEST_PATH + ".bak"), "backup créé dès la première sauvegarde")
	var corrupted := FileAccess.open(TEST_PATH, FileAccess.WRITE)
	_check(corrupted != null, "principal ouvrable pour test corruption")
	if corrupted != null:
		corrupted.store_string("JSON INVALIDE")
		corrupted.close()
	var restored := _new_telemetry()
	restored.load()
	_check(restored.is_enabled(), "fallback backup conserve le consentement")
	_check(restored.event_count() == 1, "fallback backup conserve le résumé")


func _test_clear_and_export() -> void:
	var telemetry := _new_telemetry()
	telemetry.load()
	var export := telemetry.export_json()
	var parsed: Variant = JSON.parse_string(export)
	_check(parsed is Dictionary, "export JSON valide")
	for banned in ["device_id", "player_id", "session_id", "score", "name", "email", "timestamp", "date", "latitude", "longitude"]:
		_check(not export.contains('"%s"' % banned), "export sans clé %s" % banned)
	telemetry.clear()
	_check(not telemetry.is_enabled() and telemetry.event_count() == 0, "effacement remet le défaut désactivé")
	_check(not FileAccess.file_exists(TEST_PATH), "effacement principal")
	_check(not FileAccess.file_exists(TEST_PATH + ".tmp"), "effacement tmp")
	_check(not FileAccess.file_exists(TEST_PATH + ".bak"), "effacement backup")
