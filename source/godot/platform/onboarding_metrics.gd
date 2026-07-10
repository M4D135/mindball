## OnboardingMetrics — agrégats locaux et anonymes pour la première minute.
## Aucun événement brut, identifiant ou appel réseau n'est conservé.
class_name OnboardingMetrics
extends RefCounted

const PATH := "user://ricochey_onboarding_metrics.json"
const VERSION := 1
const TUTORIAL_STEP_COUNT := 3


static func _step_default() -> Dictionary:
	return {"starts": 0, "completed": 0, "total_ms": 0}


static func default_data() -> Dictionary:
	return {
		"v": VERSION,
		"tutorial": {
			"starts": 0,
			"completed": 0,
			"abandoned": 0,
			"best_step": 0,
			"total_ms": 0,
			"steps": [_step_default(), _step_default(), _step_default()],
		},
		"first_minute": {
			"runs": 0,
			"launches": 0,
			"first_gates": 0,
			"boosts": 0,
			"losses": 0,
			"finished": 0,
			"survived": 0,
			"gameovers": 0,
			"wins": 0,
			"quits": 0,
			"total_ms": 0,
		},
	}


static func _count(value: Variant) -> int:
	var kind := typeof(value)
	if kind == TYPE_INT or kind == TYPE_FLOAT:
		return maxi(0, int(value))
	if kind == TYPE_STRING and String(value).is_valid_int():
		return maxi(0, int(String(value)))
	return 0


static func normalize(value: Variant) -> Dictionary:
	var raw := {}
	if value is Dictionary:
		raw = value
	var raw_tutorial := {}
	var tutorial_value: Variant = raw.get("tutorial", {})
	if tutorial_value is Dictionary:
		raw_tutorial = tutorial_value
	var normalized_steps: Array = []
	var raw_steps: Variant = raw_tutorial.get("steps", [])
	for i in range(TUTORIAL_STEP_COUNT):
		var raw_step := {}
		if raw_steps is Array and i < raw_steps.size() and raw_steps[i] is Dictionary:
			raw_step = raw_steps[i]
		normalized_steps.append({
			"starts": _count(raw_step.get("starts", 0)),
			"completed": _count(raw_step.get("completed", 0)),
			"total_ms": _count(raw_step.get("total_ms", 0)),
		})
	var raw_minute := {}
	var minute_value: Variant = raw.get("first_minute", {})
	if minute_value is Dictionary:
		raw_minute = minute_value
	return {
		"v": VERSION,
		"tutorial": {
			"starts": _count(raw_tutorial.get("starts", 0)),
			"completed": _count(raw_tutorial.get("completed", 0)),
			"abandoned": _count(raw_tutorial.get("abandoned", 0)),
			"best_step": clampi(_count(raw_tutorial.get("best_step", 0)), 0, TUTORIAL_STEP_COUNT),
			"total_ms": _count(raw_tutorial.get("total_ms", 0)),
			"steps": normalized_steps,
		},
		"first_minute": {
			"runs": _count(raw_minute.get("runs", 0)),
			"launches": _count(raw_minute.get("launches", 0)),
			"first_gates": _count(raw_minute.get("first_gates", 0)),
			"boosts": _count(raw_minute.get("boosts", 0)),
			"losses": _count(raw_minute.get("losses", 0)),
			"finished": _count(raw_minute.get("finished", 0)),
			"survived": _count(raw_minute.get("survived", 0)),
			"gameovers": _count(raw_minute.get("gameovers", 0)),
			"wins": _count(raw_minute.get("wins", 0)),
			"quits": _count(raw_minute.get("quits", 0)),
			"total_ms": _count(raw_minute.get("total_ms", 0)),
		},
	}


static func tutorial_started(data: Variant) -> Dictionary:
	var out := normalize(data)
	var tutorial: Dictionary = out["tutorial"]
	tutorial["starts"] = int(tutorial["starts"]) + 1
	out["tutorial"] = tutorial
	return out


static func tutorial_step_started(data: Variant, step: int) -> Dictionary:
	var out := normalize(data)
	if step < 0 or step >= TUTORIAL_STEP_COUNT:
		return out
	var tutorial: Dictionary = out["tutorial"]
	var steps: Array = tutorial["steps"]
	var item: Dictionary = steps[step]
	item["starts"] = int(item["starts"]) + 1
	steps[step] = item
	tutorial["steps"] = steps
	tutorial["best_step"] = maxi(int(tutorial["best_step"]), step + 1)
	out["tutorial"] = tutorial
	return out


static func tutorial_step_completed(data: Variant, step: int, elapsed_ms: int) -> Dictionary:
	var out := normalize(data)
	if step < 0 or step >= TUTORIAL_STEP_COUNT:
		return out
	var tutorial: Dictionary = out["tutorial"]
	var steps: Array = tutorial["steps"]
	var item: Dictionary = steps[step]
	item["completed"] = int(item["completed"]) + 1
	item["total_ms"] = int(item["total_ms"]) + maxi(0, elapsed_ms)
	steps[step] = item
	tutorial["steps"] = steps
	out["tutorial"] = tutorial
	return out


static func tutorial_finished(data: Variant, outcome: String, elapsed_ms: int) -> Dictionary:
	var out := normalize(data)
	var tutorial: Dictionary = out["tutorial"]
	if outcome == "completed":
		tutorial["completed"] = int(tutorial["completed"]) + 1
	else:
		tutorial["abandoned"] = int(tutorial["abandoned"]) + 1
	tutorial["total_ms"] = int(tutorial["total_ms"]) + maxi(0, elapsed_ms)
	out["tutorial"] = tutorial
	return out


static func first_minute_started(data: Variant) -> Dictionary:
	var out := normalize(data)
	var minute: Dictionary = out["first_minute"]
	minute["runs"] = int(minute["runs"]) + 1
	out["first_minute"] = minute
	return out


## Le contrôleur appelle cette méthode une seule fois par événement et par session.
static func first_minute_event(data: Variant, event_name: String) -> Dictionary:
	var out := normalize(data)
	var minute: Dictionary = out["first_minute"]
	var key := {
		"launch": "launches",
		"first_gate": "first_gates",
		"boost": "boosts",
		"loss": "losses",
	}.get(event_name, "")
	if key != "":
		minute[key] = int(minute[key]) + 1
	out["first_minute"] = minute
	return out


static func first_minute_finished(data: Variant, outcome: String, elapsed_ms: int) -> Dictionary:
	var out := normalize(data)
	var minute: Dictionary = out["first_minute"]
	minute["finished"] = int(minute["finished"]) + 1
	minute["total_ms"] = int(minute["total_ms"]) + clampi(elapsed_ms, 0, 60000)
	var key := {
		"survived": "survived",
		"gameover": "gameovers",
		"win": "wins",
		"quit": "quits",
	}.get(outcome, "quits")
	minute[key] = int(minute[key]) + 1
	out["first_minute"] = minute
	return out


static func summary(data: Variant) -> String:
	var normalized := normalize(data)
	var tutorial: Dictionary = normalized["tutorial"]
	var minute: Dictionary = normalized["first_minute"]
	var starts := int(tutorial["starts"])
	var completed := int(tutorial["completed"])
	var rate := 0
	if starts > 0:
		rate = int(round(float(completed) * 100.0 / float(starts)))
	return "LOCAL · TUTO %d/%d (%d%%) · 1RE MIN %d RUNS / %d PORTES" % [
		completed,
		starts,
		rate,
		int(minute["runs"]),
		int(minute["first_gates"]),
	]


static func load(path: String = PATH) -> Dictionary:
	var main: Variant = _try_load_object(path)
	if main != null:
		return normalize(main)
	var backup: Variant = _try_load_object(path + ".bak")
	if backup != null:
		return normalize(backup)
	return default_data()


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
	var parsed: Variant = parser.data
	return parsed if parsed is Dictionary else null


static func save(data: Variant, path: String = PATH) -> bool:
	var text := JSON.stringify(normalize(data))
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
