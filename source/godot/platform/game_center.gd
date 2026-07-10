## RicocheyGameCenter — authentification optionnelle et file de scores offline.
##
## Le gameplay et la sauvegarde locale ne dépendent jamais de Game Center. Sur
## iOS, un meilleur score quotidien est mis en file, envoyé après authentification
## puis retiré uniquement après l'événement natif `post_score: ok` correspondant.
class_name RicocheyGameCenter
extends RefCounted

const DailyChallenge := preload("res://platform/daily_challenge.gd")

signal changed

const PATH := "user://ricochey_game_center_queue.json"
const VERSION := 1
const LEADERBOARD_DAILY := "com.m4d135.ricochey.daily"
const MAX_QUEUE := 64
const MAX_SCORE := 1000000000000
const MAX_ATTEMPTS := 1000000
const RETRY_BASE_MS := 5000
const RETRY_MAX_MS := 21600000

const MODE_UNAVAILABLE := "unavailable"
const MODE_NATIVE := "native"
const AUTH_UNAVAILABLE := "unavailable"
const AUTH_REQUIRED := "required"
const AUTHENTICATING := "authenticating"
const AUTHENTICATED := "authenticated"
const AUTH_ERROR := "error"

var mode := MODE_UNAVAILABLE
var auth_state := AUTH_UNAVAILABLE
var last_message := ""
var last_error := ""
var player_alias := ""

var _path := PATH
var _backend: Object = null
var _queue: Array[Dictionary] = []
var _inflight_id := ""
var _next_retry_ms := 0
var _queue_enabled := false

static func default_state() -> Dictionary:
	return {"v": VERSION, "queue": []}

static func _safe_int(value: Variant, minimum: int, maximum: int, fallback: int) -> int:
	var number := float(fallback)
	if value is int or value is float:
		number = float(value)
	elif value is String:
		var text := String(value).strip_edges()
		if text.is_valid_int() or text.is_valid_float():
			number = text.to_float()
	if not is_finite(number):
		return fallback
	return int(clampf(floor(number), float(minimum), float(maximum)))

static func _short_text(value: Variant, maximum: int) -> String:
	if not value is String:
		return ""
	var text := String(value).strip_edges()
	return text.substr(0, maximum) if text.length() > maximum else text

static func normalize_item(value: Variant) -> Dictionary:
	if not value is Dictionary:
		return {}
	var raw: Dictionary = value
	var submission_id := _short_text(raw.get("submission_id", ""), 96)
	var challenge_id := DailyChallenge.normalize_id(raw.get("challenge_id", ""))
	var ruleset := _safe_int(raw.get("ruleset", 0), 0, DailyChallenge.CONTEXT_RULESET_BASE - 1, 0)
	var expected_context := DailyChallenge.submission_context_for(challenge_id, ruleset)
	var context := _safe_int(raw.get("context", -1), -1, 9000000000000000000, -1)
	var leaderboard := _short_text(raw.get("leaderboard", ""), 128)
	var score := _safe_int(raw.get("score", 0), 0, MAX_SCORE, 0)
	if submission_id == "" or challenge_id == "" or ruleset <= 0 or score <= 0 \
		or context != expected_context or leaderboard != LEADERBOARD_DAILY:
		return {}
	return {
		"submission_id": submission_id,
		"leaderboard": leaderboard,
		"score": score,
		"context": context,
		"challenge_id": challenge_id,
		"ruleset": ruleset,
		"created_ms": _safe_int(raw.get("created_ms", 0), 0, 9000000000000000000, 0),
		"attempts": _safe_int(raw.get("attempts", 0), 0, MAX_ATTEMPTS, 0),
		"last_error": _short_text(raw.get("last_error", ""), 240),
	}

static func normalize_state(value: Variant) -> Dictionary:
	var raw: Dictionary = value if value is Dictionary else {}
	var source: Variant = raw.get("queue", [])
	var normalized: Array[Dictionary] = []
	var ids := {}
	if source is Array:
		for candidate in source:
			var item := normalize_item(candidate)
			var submission_id := String(item.get("submission_id", ""))
			if item.is_empty() or ids.has(submission_id):
				continue
			ids[submission_id] = true
			normalized.append(item)
	while normalized.size() > MAX_QUEUE:
		normalized.pop_front()
	return {"v": VERSION, "queue": normalized}

func setup(path: String = PATH, backend_override: Object = null, queue_enabled_override := false) -> void:
	_path = path
	_load_state()
	if _prune_obsolete_queue():
		_save_state()
	_backend = backend_override
	if _backend == null and Engine.has_singleton("GameCenter"):
		_backend = Engine.get_singleton("GameCenter")
	_queue_enabled = queue_enabled_override or _backend != null or OS.get_name() == "iOS"
	if _backend == null:
		mode = MODE_UNAVAILABLE
		auth_state = AUTH_UNAVAILABLE
		changed.emit()
		return
	mode = MODE_NATIVE
	if _backend.has_method("is_authenticated") and bool(_backend.call("is_authenticated")):
		auth_state = AUTHENTICATED
		last_message = "Game Center connecte"
		_try_flush()
	else:
		auth_state = AUTH_REQUIRED
		request_authentication()
	changed.emit()

func request_authentication() -> bool:
	if _backend == null or not _backend.has_method("authenticate"):
		return false
	if auth_state == AUTHENTICATING:
		return true
	var result: Variant = _backend.call("authenticate")
	if result != null and int(result) != OK:
		auth_state = AUTH_ERROR
		last_error = "Authentification Game Center indisponible"
		last_message = last_error
		changed.emit()
		return false
	auth_state = AUTHENTICATING
	last_message = "Connexion Game Center..."
	changed.emit()
	return true

func enqueue_daily(submission_id: String, challenge_id: String, ruleset: int, score: int) -> bool:
	if not _queue_enabled:
		return false
	var safe_id := _short_text(submission_id, 96)
	var safe_challenge := DailyChallenge.normalize_id(challenge_id)
	var context := DailyChallenge.submission_context_for(safe_challenge, ruleset)
	var safe_score := clampi(score, 0, MAX_SCORE)
	if safe_id == "" or safe_challenge != DailyChallenge.current_id() \
		or ruleset != DailyChallenge.RULESET_VERSION or context < 0 or safe_score <= 0:
		return false
	for item in _queue:
		if String(item.get("submission_id", "")) == safe_id:
			return true
	var previous := _queue.duplicate(true)
	var compacted: Array[Dictionary] = []
	for item in _queue:
		var same_context := int(item.get("context", -1)) == context
		if same_context and String(item.get("submission_id", "")) != _inflight_id:
			if int(item.get("score", 0)) >= safe_score:
				return true
			continue
		compacted.append(item)
	_queue = compacted
	_queue.append({
		"submission_id": safe_id,
		"leaderboard": LEADERBOARD_DAILY,
		"score": safe_score,
		"context": context,
		"challenge_id": safe_challenge,
		"ruleset": ruleset,
		"created_ms": int(Time.get_unix_time_from_system() * 1000.0),
		"attempts": 0,
		"last_error": "",
	})
	while _queue.size() > MAX_QUEUE:
		_queue.pop_front()
	if not _save_state():
		_queue = previous
		last_error = "File Game Center non sauvegardee"
		changed.emit()
		return false
	last_message = "Score quotidien en attente de Game Center"
	changed.emit()
	_try_flush()
	return true

func poll() -> void:
	if _backend == null:
		return
	if _backend.has_method("get_pending_event_count") and _backend.has_method("pop_pending_event"):
		var count := mini(32, maxi(0, int(_backend.call("get_pending_event_count"))))
		for _index in range(count):
			_handle_event(_backend.call("pop_pending_event"))
	_try_flush()

func retry_now() -> bool:
	_next_retry_ms = 0
	last_error = ""
	if auth_state != AUTHENTICATED:
		return request_authentication()
	return _try_flush()

func show_daily_leaderboard() -> bool:
	if _backend == null or not _backend.has_method("show_game_center"):
		last_message = "Classement Game Center disponible sur iOS"
		changed.emit()
		return false
	if auth_state != AUTHENTICATED:
		request_authentication()
		return false
	var result: Variant = _backend.call("show_game_center", {
		"view": "leaderboards",
		"leaderboard_name": LEADERBOARD_DAILY,
	})
	if result != null and int(result) != OK:
		last_error = "Classement Game Center indisponible"
		last_message = last_error
		changed.emit()
		return false
	return true

func pending_score_count() -> int:
	return _queue.size()

func status_label() -> String:
	if not _queue_enabled:
		return "CLASSEMENT GAME CENTER SUR IOS" if last_message != "" else ""
	if auth_state == AUTHENTICATING:
		return "GC CONNEXION"
	if not _queue.is_empty():
		return "GC ATTENTE %d" % _queue.size()
	if auth_state == AUTHENTICATED:
		return "GC OK"
	return "GC HORS LIGNE"

func queue_snapshot() -> Array[Dictionary]:
	return _queue.duplicate(true)

func clear_queue(path: String = "") -> void:
	if path != "":
		_path = path
	_queue.clear()
	_inflight_id = ""
	for suffix in ["", ".tmp", ".bak"]:
		var target := _path + String(suffix)
		if FileAccess.file_exists(target):
			DirAccess.remove_absolute(target)

func _try_flush() -> bool:
	if _prune_obsolete_queue():
		_save_state()
	if _backend == null or auth_state != AUTHENTICATED or _queue.is_empty() or _inflight_id != "":
		return false
	if Time.get_ticks_msec() < _next_retry_ms:
		return false
	if not _backend.has_method("post_score"):
		return false
	var item := _queue[0]
	var result: Variant = _backend.call("post_score", {
		"submission_id": String(item["submission_id"]),
		"category": String(item["leaderboard"]),
		"score": int(item["score"]),
		"context": int(item["context"]),
	})
	if result != null and int(result) != OK:
		_mark_failure(String(item["submission_id"]), "Envoi Game Center refuse")
		if int(result) == ERR_UNAUTHORIZED:
			auth_state = AUTH_REQUIRED
			request_authentication()
		return false
	_inflight_id = String(item["submission_id"])
	last_message = "Score Game Center en cours..."
	changed.emit()
	return true

func _handle_event(payload: Variant) -> void:
	if not payload is Dictionary:
		return
	var event: Dictionary = payload
	match String(event.get("type", "")):
		"authentication":
			if String(event.get("result", "")) == "ok":
				auth_state = AUTHENTICATED
				player_alias = _short_text(event.get("alias", ""), 80)
				last_error = ""
				last_message = "Game Center connecte"
				_next_retry_ms = 0
				changed.emit()
				_try_flush()
			else:
				auth_state = AUTH_ERROR
				last_error = _short_text(event.get("error_description", "Connexion refusee"), 240)
				last_message = "Game Center hors ligne"
				changed.emit()
		"post_score":
			var submission_id := _short_text(event.get("submission_id", ""), 96)
			if submission_id == "" or submission_id != _inflight_id:
				return
			_inflight_id = ""
			if String(event.get("result", "")) == "ok":
				_remove_submission(submission_id)
				last_error = ""
				last_message = "Score Game Center synchronise"
				_next_retry_ms = 0
				_save_state()
				changed.emit()
				_try_flush()
			else:
				var error_text := _short_text(event.get("error_description", "Erreur reseau Game Center"), 240)
				_mark_failure(submission_id, error_text)
		"show_game_center":
			last_message = "Classement ferme"
			changed.emit()

func _remove_submission(submission_id: String) -> void:
	var kept: Array[Dictionary] = []
	for item in _queue:
		if String(item.get("submission_id", "")) != submission_id:
			kept.append(item)
	_queue = kept

func _prune_obsolete_queue() -> bool:
	var today := DailyChallenge.current_id()
	var kept: Array[Dictionary] = []
	var changed_queue := false
	for item in _queue:
		var current := String(item.get("challenge_id", "")) == today \
			and int(item.get("ruleset", 0)) == DailyChallenge.RULESET_VERSION
		if current or String(item.get("submission_id", "")) == _inflight_id:
			kept.append(item)
		else:
			changed_queue = true
	_queue = kept
	return changed_queue

func _mark_failure(submission_id: String, error_text: String) -> void:
	for item in _queue:
		if String(item.get("submission_id", "")) == submission_id:
			item["attempts"] = mini(MAX_ATTEMPTS, int(item.get("attempts", 0)) + 1)
			item["last_error"] = _short_text(error_text, 240)
			var exponent := mini(12, int(item["attempts"]) - 1)
			_next_retry_ms = Time.get_ticks_msec() + mini(RETRY_MAX_MS, RETRY_BASE_MS * (1 << maxi(0, exponent)))
			break
	last_error = error_text
	last_message = "Score conserve hors ligne"
	_save_state()
	changed.emit()

func _load_state() -> void:
	var state := default_state()
	var main := _try_load(_path)
	if main != null:
		state = normalize_state(main)
	else:
		var backup := _try_load(_path + ".bak")
		if backup != null:
			state = normalize_state(backup)
	_queue.clear()
	var loaded_queue: Variant = state.get("queue", [])
	if loaded_queue is Array:
		for item in loaded_queue:
			if item is Dictionary:
				_queue.append(item)

func _try_load(path: String) -> Variant:
	if not FileAccess.file_exists(path):
		return null
	var file := FileAccess.open(path, FileAccess.READ)
	if file == null:
		return null
	var parser := JSON.new()
	var error := parser.parse(file.get_as_text())
	file.close()
	return parser.data if error == OK and parser.data is Dictionary else null

func _save_state() -> bool:
	var text := JSON.stringify(normalize_state({"v": VERSION, "queue": _queue}))
	var temporary := _path + ".tmp"
	var file := FileAccess.open(temporary, FileAccess.WRITE)
	if file == null:
		return false
	file.store_string(text)
	file.close()
	var directory := DirAccess.open(_path.get_base_dir())
	if directory == null or directory.rename(temporary, _path) != OK:
		return false
	var backup := FileAccess.open(_path + ".bak", FileAccess.WRITE)
	if backup != null:
		backup.store_string(text)
		backup.close()
	return true
