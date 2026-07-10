## RunCheckpoint — contrat portable de reprise d'une run Ricochey.
##
## Une sauvegarde ACTIVE représente le début du dernier stage validé, jamais une
## image arbitraire au milieu d'un obstacle. Après un crash, le joueur reprend donc
## sans perdre les stages terminés et sans pouvoir farmer le score d'un demi-stage.
## Une sauvegarde TERMINAL conserve une récompense en attente jusqu'à ce que le
## profil ait été écrit. Le run_id permet au profil de rendre cette écriture idempotente.
class_name RunCheckpoint
extends RefCounted

const DailyChallenge := preload("res://platform/daily_challenge.gd")

const PATH := "user://ricochey_run_checkpoint.json"
const VERSION := 2
const MODES := ["official", "generated", "infinite", "personal", "daily"]
const MAX_STAGE := 5000000
const MAX_SCALAR := 1000000000000
const MAX_LIVES := 99
const MAX_CONTINUES := 3
const MAX_STAGE_TIME := 3600.0
const MAX_RUN_ID_LENGTH := 96


static func _number(value: Variant, fallback := 0.0) -> float:
	var out := fallback
	if typeof(value) == TYPE_INT or typeof(value) == TYPE_FLOAT:
		out = float(value)
	elif typeof(value) == TYPE_STRING:
		var text := String(value).strip_edges()
		if text.is_valid_float() or text.is_valid_int():
			out = text.to_float()
	return out if is_finite(out) else fallback


static func _int_in(value: Variant, minimum: int, maximum: int, fallback: int) -> int:
	var number := floor(_number(value, float(fallback)))
	if number <= float(minimum):
		return minimum
	if number >= float(maximum):
		return maximum
	return int(number)


static func _float_in(value: Variant, minimum: float, maximum: float, fallback: float) -> float:
	return clampf(_number(value, fallback), minimum, maximum)


static func _run_id(value: Variant) -> String:
	if typeof(value) != TYPE_STRING:
		return ""
	var out := String(value).strip_edges()
	if out.length() > MAX_RUN_ID_LENGTH:
		out = out.substr(0, MAX_RUN_ID_LENGTH)
	return out


## Retourne {} si le document ne peut pas désigner une reprise sûre.
static func normalize(value: Variant) -> Dictionary:
	if not value is Dictionary:
		return {}
	var raw: Dictionary = value
	var run_id := _run_id(raw.get("run_id", ""))
	var mode := String(raw.get("mode", ""))
	var status := String(raw.get("status", "active"))
	if run_id == "" or not mode in MODES or not status in ["active", "terminal"]:
		return {}
	var challenge_id := DailyChallenge.normalize_id(raw.get("challenge_id", ""))
	var challenge_ruleset := _int_in(raw.get("challenge_ruleset", 0), 0, 1000000, 0)
	if mode == "daily" and (challenge_id == "" or challenge_ruleset <= 0):
		return {}
	if mode != "daily":
		challenge_id = ""
		challenge_ruleset = 0
	var stage := _int_in(raw.get("stage", 1), 1, MAX_STAGE, 1)
	return {
		"v": VERSION,
		"status": status,
		"run_id": run_id,
		"mode": mode,
		"challenge_id": challenge_id,
		"challenge_ruleset": challenge_ruleset,
		"challenge_complete": mode == "daily" and raw.get("challenge_complete", false) is bool and bool(raw.get("challenge_complete", false)),
		"stage": stage,
		"score": _int_in(raw.get("score", 0), 0, MAX_SCALAR, 0),
		"lives": _int_in(raw.get("lives", 1), 1, MAX_LIVES, 1),
		"walls_broken": _int_in(raw.get("walls_broken", 0), 0, MAX_SCALAR, 0),
		"continues": _int_in(raw.get("continues", MAX_CONTINUES), 0, MAX_CONTINUES, MAX_CONTINUES),
		"difficulty": _int_in(raw.get("difficulty", 1), 0, 2, 1),
		"stage_time": _float_in(raw.get("stage_time", 60.0), 1.0, MAX_STAGE_TIME, 60.0),
		"baseline_score": _int_in(raw.get("baseline_score", 0), 0, MAX_SCALAR, 0),
		"baseline_walls": _int_in(raw.get("baseline_walls", 0), 0, MAX_SCALAR, 0),
		"baseline_stage": _int_in(raw.get("baseline_stage", stage), 1, MAX_STAGE, stage),
		"final_score": _int_in(raw.get("final_score", 0), 0, MAX_SCALAR, 0),
		"final_walls": _int_in(raw.get("final_walls", 0), 0, MAX_SCALAR, 0),
		"final_stage": _int_in(raw.get("final_stage", stage), 1, MAX_STAGE, stage),
		"reward_score": _int_in(raw.get("reward_score", 0), 0, MAX_SCALAR, 0),
		"reward_walls": _int_in(raw.get("reward_walls", 0), 0, MAX_SCALAR, 0),
		"reward_stage": _int_in(raw.get("reward_stage", 1), 1, MAX_STAGE, 1),
	}


static func make_active(run_id: String, mode: String, state: Dictionary) -> Dictionary:
	var raw := state.duplicate(true)
	raw["v"] = VERSION
	raw["status"] = "active"
	raw["run_id"] = run_id
	raw["mode"] = mode
	return normalize(raw)


static func make_terminal(active: Dictionary, final_state: Dictionary) -> Dictionary:
	var raw := normalize(active)
	if raw.is_empty():
		return {}
	raw["status"] = "terminal"
	for key in ["final_score", "final_walls", "final_stage", "reward_score", "reward_walls", "reward_stage", "challenge_complete"]:
		if final_state.has(key):
			raw[key] = final_state[key]
	return normalize(raw)


static func load(path: String = PATH) -> Dictionary:
	var main: Variant = _try_load_object(path)
	var normalized := normalize(main)
	if not normalized.is_empty():
		return normalized
	var backup: Variant = _try_load_object(path + ".bak")
	return normalize(backup)


static func _try_load_object(path: String) -> Variant:
	if not FileAccess.file_exists(path):
		return null
	var file := FileAccess.open(path, FileAccess.READ)
	if file == null:
		return null
	var text := file.get_as_text()
	file.close()
	var parser := JSON.new()
	if parser.parse(text) != OK:
		return null
	return parser.data if parser.data is Dictionary else null


## Écriture atomique et backup dernier-bon-connu, identiques sur Web et natif.
static func save(checkpoint: Variant, path: String = PATH) -> bool:
	var normalized := normalize(checkpoint)
	if normalized.is_empty():
		return false
	var text := JSON.stringify(normalized)
	var tmp_path := path + ".tmp"
	var file := FileAccess.open(tmp_path, FileAccess.WRITE)
	if file == null:
		return false
	file.store_string(text)
	file.close()
	var directory := DirAccess.open(path.get_base_dir())
	if directory == null or directory.rename(tmp_path, path) != OK:
		return false
	var backup := FileAccess.open(path + ".bak", FileAccess.WRITE)
	if backup != null:
		backup.store_string(text)
		backup.close()
	return true


static func clear(path: String = PATH) -> void:
	for candidate in [path, path + ".tmp", path + ".bak"]:
		if FileAccess.file_exists(candidate):
			DirAccess.remove_absolute(candidate)
