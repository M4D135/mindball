extends SceneTree

const GameCenter := preload("res://platform/game_center.gd")
const Daily := preload("res://platform/daily_challenge.gd")

const TEST_PATH := "user://test_ricochey_game_center_queue.json"

class MockGameCenter:
	extends RefCounted

	var authenticated := false
	var authenticate_calls := 0
	var posted: Array[Dictionary] = []
	var shown: Array[Dictionary] = []
	var events: Array[Dictionary] = []
	var post_result := OK

	func authenticate():
		authenticate_calls += 1
		return OK

	func is_authenticated() -> bool:
		return authenticated

	func post_score(payload: Dictionary):
		posted.append(payload.duplicate(true))
		return post_result

	func show_game_center(payload: Dictionary):
		shown.append(payload.duplicate(true))
		return OK

	func get_pending_event_count() -> int:
		return events.size()

	func pop_pending_event() -> Dictionary:
		return events.pop_front()

	func emit_event(payload: Dictionary) -> void:
		events.append(payload)

var _ok := true

func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  FAIL " + message)

func _initialize() -> void:
	var cleanup := GameCenter.new()
	cleanup.clear_queue(TEST_PATH)
	_test_queue_and_native_ack()
	_test_corruption_recovery()
	cleanup.clear_queue(TEST_PATH)
	if _ok:
		print("✅ GAME CENTER: auth optionnelle + queue offline + ack exact + contexte")
	else:
		printerr("❌ GAME CENTER")
	quit(0 if _ok else 1)

func _test_queue_and_native_ack() -> void:
	var today := Daily.current_id()
	var mock := MockGameCenter.new()
	var service := GameCenter.new()
	service.setup(TEST_PATH, mock, true)
	_check(service.auth_state == GameCenter.AUTHENTICATING and mock.authenticate_calls == 1, "authentification demandee au setup")
	_check(not service.enqueue_daily("run-old", "2026-07-09", Daily.RULESET_VERSION, 9999), "ancien jour jamais soumis a l'occurrence courante")
	_check(service.enqueue_daily("run-low", today, Daily.RULESET_VERSION, 1200), "score offline ajoute")
	_check(service.enqueue_daily("run-best", today, Daily.RULESET_VERSION, 1800), "meilleur score remplace ancien")
	_check(service.pending_score_count() == 1, "queue coalesce un contexte quotidien")
	_check(int(service.queue_snapshot()[0]["score"]) == 1800, "meilleur score conserve")
	_check(service.enqueue_daily("run-best", today, Daily.RULESET_VERSION, 1800), "enqueue idempotent")

	mock.authenticated = true
	mock.emit_event({"type": "authentication", "result": "ok", "alias": "Pilote"})
	service.poll()
	_check(service.auth_state == GameCenter.AUTHENTICATED, "auth event accepte")
	_check(mock.posted.size() == 1, "flush lance apres auth")
	var sent := mock.posted[0]
	_check(String(sent["submission_id"]) == "run-best", "submission id exacte")
	_check(String(sent["category"]) == GameCenter.LEADERBOARD_DAILY, "leaderboard exacte")
	_check(int(sent["score"]) == 1800, "score entier exact")
	_check(int(sent["context"]) == Daily.submission_context(today), "contexte jour+ruleset exact")

	mock.emit_event({
		"type": "post_score",
		"result": "error",
		"submission_id": "ack-inconnu",
	})
	service.poll()
	_check(service.pending_score_count() == 1, "ack etranger ignore")
	_check(int(service.queue_snapshot()[0]["attempts"]) == 0, "ack etranger ne mute pas la queue")

	mock.emit_event({
		"type": "post_score",
		"result": "error",
		"submission_id": "run-best",
		"error_description": "hors ligne",
	})
	service.poll()
	_check(service.pending_score_count() == 1, "erreur conserve le score")
	_check(int(service.queue_snapshot()[0]["attempts"]) == 1, "tentative echouee comptee")
	_check(service.status_label().contains("ATTENTE"), "etat attente visible")

	service.retry_now()
	_check(mock.posted.size() == 2, "retry renvoie le score")
	mock.emit_event({"type": "post_score", "result": "ok", "submission_id": "run-best"})
	service.poll()
	_check(service.pending_score_count() == 0, "ack exact retire le score")
	_check(service.status_label() == "GC OK", "synchronisation visible")
	_check(service.show_daily_leaderboard(), "classement ouvrable apres auth")
	_check(mock.shown.size() == 1 and String(mock.shown[0]["leaderboard_name"]) == GameCenter.LEADERBOARD_DAILY, "vue leaderboard ciblee")

	# Un refus synchrone reste hors vol et peut être retenté sans faux ack.
	mock.post_result = ERR_CANT_CONNECT
	_check(service.enqueue_daily("run-sync-refused", today, Daily.RULESET_VERSION, 2000), "score conserve si appel natif refuse")
	_check(service.pending_score_count() == 1 and int(service.queue_snapshot()[0]["attempts"]) == 1, "refus synchrone compte sans perdre le score")
	mock.post_result = OK
	service.retry_now()
	_check(mock.posted.size() == 4, "refus synchrone retentable immediatement")
	mock.emit_event({"type": "post_score", "result": "ok", "submission_id": "run-sync-refused"})
	service.poll()
	_check(service.pending_score_count() == 0, "ack apres retry retire le score")

	# Un nouveau best courant survit au redemarrage du service tant que son ack manque.
	_check(service.enqueue_daily("run-later", today, Daily.RULESET_VERSION, 2100), "nouveau best courant ajoute")
	var offline := GameCenter.new()
	offline.setup(TEST_PATH, null, true)
	_check(offline.pending_score_count() == 1, "queue offline persiste")
	_check(String(offline.queue_snapshot()[0]["submission_id"]) == "run-later", "item roundtrip intact")

func _test_corruption_recovery() -> void:
	var service := GameCenter.new()
	service.setup(TEST_PATH, null, true)
	var file := FileAccess.open(TEST_PATH, FileAccess.WRITE)
	_check(file != null, "queue principale corruptible")
	if file != null:
		file.store_string("{ casse ,,,")
		file.close()
	var recovered := GameCenter.new()
	recovered.setup(TEST_PATH, null, true)
	_check(recovered.pending_score_count() == 1, "backup Game Center recupere")
