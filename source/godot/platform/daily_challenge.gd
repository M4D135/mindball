## RicocheyDailyChallenge — défi UTC déterministe et suivi local sain.
##
## Tous les joueurs reçoivent les mêmes cinq niveaux pour une date donnée. Les
## niveaux sont tirés dans cinq tranches croissantes de l'Épisode 1 : le défi reste
## varié sans produire une courbe de difficulté incohérente. La série récompense
## une participation quotidienne, pas une victoire obligatoire.
class_name RicocheyDailyChallenge
extends RefCounted

const PATH := "user://ricochey_daily.json"
const VERSION := 1
const RULESET_VERSION := 1
const CONTEXT_RULESET_BASE := 1000000
const STAGE_COUNT := 5
const DIFFICULTY := 1
const MAX_SCORE := 1000000000000
const MAX_STAGE := 5000000
const MAX_ATTEMPTS := 1000000000
const MAX_STREAK := 1000000
const MAX_RUN_ID_LENGTH := 96

static func current_id() -> String:
	var utc := Time.get_datetime_dict_from_system(true)
	return "%04d-%02d-%02d" % [int(utc.get("year", 1970)), int(utc.get("month", 1)), int(utc.get("day", 1))]

static func normalize_id(value: Variant) -> String:
	if not value is String:
		return ""
	var text := String(value).strip_edges()
	var parts := text.split("-", false)
	if parts.size() != 3 or String(parts[0]).length() != 4 or String(parts[1]).length() != 2 or String(parts[2]).length() != 2:
		return ""
	for part in parts:
		if not String(part).is_valid_int():
			return ""
	var year := String(parts[0]).to_int()
	var month := String(parts[1]).to_int()
	var day := String(parts[2]).to_int()
	if year < 2000 or year > 9999 or month < 1 or month > 12:
		return ""
	if day < 1 or day > _days_in_month(year, month):
		return ""
	return "%04d-%02d-%02d" % [year, month, day]

static func _days_in_month(year: int, month: int) -> int:
	if month == 2:
		var leap := year % 4 == 0 and (year % 100 != 0 or year % 400 == 0)
		return 29 if leap else 28
	return 30 if month in [4, 6, 9, 11] else 31

## Jour civil depuis 1970-01-01. L'algorithme JDN évite tout fuseau local.
static func day_index(challenge_id: String) -> int:
	var safe_id := normalize_id(challenge_id)
	if safe_id == "":
		return -1
	var parts := safe_id.split("-", false)
	var year := String(parts[0]).to_int()
	var month := String(parts[1]).to_int()
	var day := String(parts[2]).to_int()
	var a := int(float(14 - month) / 12.0)
	var shifted_year := year + 4800 - a
	var shifted_month := month + 12 * a - 3
	var julian_day := day \
		+ int(float(153 * shifted_month + 2) / 5.0) \
		+ 365 * shifted_year \
		+ int(float(shifted_year) / 4.0) \
		- int(float(shifted_year) / 100.0) \
		+ int(float(shifted_year) / 400.0) \
		- 32045
	return julian_day - 2440588

static func seed_for(challenge_id: String) -> int:
	var safe_id := normalize_id(challenge_id)
	if safe_id == "":
		return 0
	var hash := 2166136261
	for byte in ("RICOCHEY-DAILY-V%d|%s" % [RULESET_VERSION, safe_id]).to_utf8_buffer():
		hash = int((hash ^ int(byte)) * 16777619) & 0xffffffff
	return hash

## Contexte portable pour un futur score distant. Incrémenter RULESET_VERSION si
## la sélection ou le contenu du pack quotidien change de façon incompatible.
static func submission_context(challenge_id: String) -> int:
	return submission_context_for(challenge_id, RULESET_VERSION)

static func submission_context_for(challenge_id: String, ruleset: int) -> int:
	var day := day_index(challenge_id)
	if day < 0 or ruleset <= 0 or ruleset >= CONTEXT_RULESET_BASE:
		return -1
	return day * CONTEXT_RULESET_BASE + ruleset

static func _next_seed(seed: int) -> int:
	return int((1664525 * seed + 1013904223) & 0xffffffff)

static func selected_indexes(level_count: int, challenge_id: String, wanted := STAGE_COUNT) -> Array[int]:
	var total := maxi(0, level_count)
	var count := mini(maxi(0, wanted), total)
	var out: Array[int] = []
	if count <= 0 or normalize_id(challenge_id) == "":
		return out
	var state := seed_for(challenge_id)
	for slot in range(count):
		state = _next_seed(state)
		var first := int(floor(float(slot * total) / float(count)))
		var after := int(floor(float((slot + 1) * total) / float(count)))
		var span := maxi(1, after - first)
		out.append(first + int(state % span))
	return out

static func build_pack(source_pack: Dictionary, challenge_id: String) -> Dictionary:
	var safe_id := normalize_id(challenge_id)
	var raw_levels: Variant = source_pack.get("levels", [])
	var source_levels: Array = raw_levels if raw_levels is Array else []
	var levels: Array = []
	for index in selected_indexes(source_levels.size(), safe_id):
		var level: Variant = source_levels[index]
		levels.append(level.duplicate(true) if level is Dictionary or level is Array else level)
	return {
		"title": "Defi quotidien %s" % safe_id,
		"levels": levels,
		"library": (source_pack.get("library", []) as Array).duplicate(true) if source_pack.get("library", []) is Array else [],
		"recent_colors": (source_pack.get("recent_colors", []) as Array).duplicate(true) if source_pack.get("recent_colors", []) is Array else [],
	}

static func default_state() -> Dictionary:
	return {
		"v": VERSION,
		"ruleset": RULESET_VERSION,
		"current_id": "",
		"best_score": 0,
		"best_stage": 0,
		"attempts": 0,
		"cleared": false,
		"streak": 0,
		"best_streak": 0,
		"last_played_day": -1,
		"last_run_id": "",
	}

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

static func _run_id(value: Variant) -> String:
	if not value is String:
		return ""
	var out := String(value).strip_edges()
	return out.substr(0, MAX_RUN_ID_LENGTH) if out.length() > MAX_RUN_ID_LENGTH else out

static func normalize_state(value: Variant) -> Dictionary:
	var raw: Dictionary = value if value is Dictionary else {}
	var current := normalize_id(raw.get("current_id", ""))
	var last_day := _safe_int(raw.get("last_played_day", -1), -1, 4000000, -1)
	return {
		"v": VERSION,
		"ruleset": _safe_int(raw.get("ruleset", 1), 1, CONTEXT_RULESET_BASE - 1, 1),
		"current_id": current,
		"best_score": _safe_int(raw.get("best_score", 0), 0, MAX_SCORE, 0),
		"best_stage": _safe_int(raw.get("best_stage", 0), 0, MAX_STAGE, 0),
		"attempts": _safe_int(raw.get("attempts", 0), 0, MAX_ATTEMPTS, 0),
		"cleared": raw.get("cleared", false) is bool and bool(raw.get("cleared", false)),
		"streak": _safe_int(raw.get("streak", 0), 0, MAX_STREAK, 0),
		"best_streak": _safe_int(raw.get("best_streak", 0), 0, MAX_STREAK, 0),
		"last_played_day": last_day,
		"last_run_id": _run_id(raw.get("last_run_id", "")),
	}

static func load_state(path: String = PATH) -> Dictionary:
	var main := _try_load_state(path)
	if main != null:
		return normalize_state(main)
	var backup := _try_load_state(path + ".bak")
	return normalize_state(backup) if backup != null else default_state()

static func _try_load_state(path: String) -> Variant:
	if not FileAccess.file_exists(path):
		return null
	var file := FileAccess.open(path, FileAccess.READ)
	if file == null:
		return null
	var parser := JSON.new()
	var error := parser.parse(file.get_as_text())
	file.close()
	return parser.data if error == OK and parser.data is Dictionary else null

static func save_state(state: Dictionary, path: String = PATH) -> bool:
	var text := JSON.stringify(normalize_state(state))
	var temporary := path + ".tmp"
	var file := FileAccess.open(temporary, FileAccess.WRITE)
	if file == null:
		return false
	file.store_string(text)
	file.close()
	var directory := DirAccess.open(path.get_base_dir())
	if directory == null or directory.rename(temporary, path) != OK:
		return false
	var backup := FileAccess.open(path + ".bak", FileAccess.WRITE)
	if backup != null:
		backup.store_string(text)
		backup.close()
	return true

static func clear_state(path: String = PATH) -> void:
	for suffix in ["", ".tmp", ".bak"]:
		var target := path + String(suffix)
		if FileAccess.file_exists(target):
			DirAccess.remove_absolute(target)

static func view_for(state: Dictionary, challenge_id: String) -> Dictionary:
	var clean := normalize_state(state)
	var safe_id := normalize_id(challenge_id)
	var day := day_index(safe_id)
	var same_day := safe_id != "" and String(clean["current_id"]) == safe_id and int(clean["ruleset"]) == RULESET_VERSION
	var active_streak := int(clean["streak"]) if day >= 0 and int(clean["last_played_day"]) >= day - 1 else 0
	return {
		"id": safe_id,
		"best_score": int(clean["best_score"]) if same_day else 0,
		"best_stage": int(clean["best_stage"]) if same_day else 0,
		"attempts": int(clean["attempts"]) if same_day else 0,
		"cleared": bool(clean["cleared"]) if same_day else false,
		"played_today": same_day and int(clean["attempts"]) > 0,
		"streak": active_streak,
		"best_streak": int(clean["best_streak"]),
	}

## Idempotent par run_id : une reprise après crash ne double jamais tentative/série.
static func record_result(run_id: String, challenge_id: String, score: int, stage: int, cleared: bool, path: String = PATH, ruleset := RULESET_VERSION) -> Dictionary:
	var safe_run := _run_id(run_id)
	var safe_id := normalize_id(challenge_id)
	var day := day_index(safe_id)
	var safe_ruleset := _safe_int(ruleset, 0, CONTEXT_RULESET_BASE - 1, 0)
	if safe_run == "" or safe_id == "" or day < 0 or safe_ruleset <= 0:
		return {"ok": false, "duplicate": false, "improved": false}
	var state := load_state(path)
	if String(state.get("last_run_id", "")) == safe_run:
		var duplicate := view_for(state, safe_id)
		duplicate["ok"] = true
		duplicate["duplicate"] = true
		duplicate["improved"] = false
		return duplicate

	var last_day := int(state.get("last_played_day", -1))
	var same_context := String(state.get("current_id", "")) == safe_id \
		and int(state.get("ruleset", 1)) == safe_ruleset
	var previous_best := int(state.get("best_score", 0)) if same_context else 0
	var improved := false
	if day >= last_day:
		if not same_context:
			state["current_id"] = safe_id
			state["ruleset"] = safe_ruleset
			state["best_score"] = 0
			state["best_stage"] = 0
			state["attempts"] = 0
			state["cleared"] = false
		if last_day != day:
			state["streak"] = int(state.get("streak", 0)) + 1 if last_day == day - 1 else 1
			state["best_streak"] = maxi(int(state.get("best_streak", 0)), int(state["streak"]))
			state["last_played_day"] = day
		state["attempts"] = mini(MAX_ATTEMPTS, int(state.get("attempts", 0)) + 1)
		var safe_score := clampi(score, 0, MAX_SCORE)
		improved = safe_score > previous_best
		state["best_score"] = maxi(int(state.get("best_score", 0)), safe_score)
		state["best_stage"] = maxi(int(state.get("best_stage", 0)), clampi(stage, 0, MAX_STAGE))
		state["cleared"] = bool(state.get("cleared", false)) or cleared
	state["last_run_id"] = safe_run
	if not save_state(state, path):
		return {"ok": false, "duplicate": false, "improved": false}
	var out := view_for(state, safe_id)
	out["ok"] = true
	out["duplicate"] = false
	out["improved"] = improved
	return out
