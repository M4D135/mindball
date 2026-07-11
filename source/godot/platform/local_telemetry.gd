## Résumés de stage strictement locaux et volontaires.
## Aucun événement n'est écrit avant l'opt-in et aucun chemin réseau n'existe ici.
class_name LocalTelemetry
extends RefCounted

const PATH := "user://ricochey_local_telemetry.json"
const VERSION := 1
const MAX_EVENTS := 256
const ALLOWED_MODES := ["episode1", "episode2", "episode3", "infinite", "personal", "daily"]
const LEGACY_MODE_ALIASES := {"official": "episode1", "generated": "episode1"}
const ALLOWED_OUTCOMES := ["cleared", "gameover", "quit"]

var _path: String
var _data: Dictionary


func _init(path: String = PATH) -> void:
	_path = PATH if path.is_empty() else path
	_data = default_data()


func default_data() -> Dictionary:
	return {"v": VERSION, "enabled": false, "events": []}


func normalize(raw: Variant) -> Dictionary:
	if not raw is Dictionary:
		return default_data()
	var source: Dictionary = raw
	# Un schéma inconnu échoue fermé : pas de consentement hérité, pas d'événement interprété.
	if int(source.get("v", 0)) != VERSION:
		return default_data()
	var enabled_value: Variant = source.get("enabled", false)
	var events: Array = []
	var raw_events: Variant = source.get("events", [])
	if raw_events is Array:
		for raw_event in raw_events:
			var event := _normalize_event(raw_event)
			if not event.is_empty():
				events.append(event)
	if events.size() > MAX_EVENTS:
		events = events.slice(events.size() - MAX_EVENTS)
	return {
		"v": VERSION,
		"enabled": enabled_value is bool and bool(enabled_value),
		"events": events,
	}


func snapshot() -> Dictionary:
	return normalize(_data).duplicate(true)


func event_count() -> int:
	return int((normalize(_data).get("events", []) as Array).size())


func is_enabled() -> bool:
	return bool(normalize(_data).get("enabled", false))


## Renvoie true seulement si le consentement a réellement changé.
func set_enabled(enabled: bool) -> bool:
	_data = normalize(_data)
	if bool(_data.get("enabled", false)) == enabled:
		return false
	_data["enabled"] = enabled
	return true


## Ajoute un résumé normalisé quand l'opt-in est actif.
func record_stage_result(fields: Dictionary) -> bool:
	_data = normalize(_data)
	if not bool(_data.get("enabled", false)):
		return false
	var raw := fields.duplicate(true)
	raw["type"] = "stage_result"
	var event := _normalize_event(raw)
	if event.is_empty():
		return false
	var events: Array = _data.get("events", [])
	events.append(event)
	while events.size() > MAX_EVENTS:
		events.pop_front()
	_data["events"] = events
	return true


## Fichier absent = état désactivé en mémoire, sans aucune écriture au boot.
func load() -> void:
	var loaded := _try_load(_path)
	if loaded.is_empty():
		loaded = _try_load(_path + ".bak")
	_data = default_data() if loaded.is_empty() else normalize(loaded)


## Écriture atomique du principal, puis miroir dernier-bon-connu dès la première save.
func save() -> bool:
	_data = normalize(_data)
	var text := JSON.stringify(_data)
	var tmp_path := _path + ".tmp"
	var file := FileAccess.open(tmp_path, FileAccess.WRITE)
	if file == null:
		return false
	file.store_string(text)
	file.close()
	var directory := DirAccess.open(_path.get_base_dir())
	if directory == null or directory.rename(tmp_path, _path) != OK:
		return false
	var backup := FileAccess.open(_path + ".bak", FileAccess.WRITE)
	if backup != null:
		backup.store_string(text)
		backup.close()
	return true


func clear() -> void:
	for candidate in [_path, _path + ".tmp", _path + ".bak"]:
		if FileAccess.file_exists(candidate):
			DirAccess.remove_absolute(candidate)
	_data = default_data()


func export_json() -> String:
	return JSON.stringify(normalize(_data), "\t")


## `ready` après une vie perdue n'est jamais un abandon.
static func terminal_outcome(previous_status: String, current_status: String) -> String:
	if current_status == "gameover":
		return "gameover"
	if current_status == "title" and previous_status in ["playing", "paused"]:
		return "quit"
	return ""


func _try_load(path: String) -> Dictionary:
	if not FileAccess.file_exists(path):
		return {}
	var file := FileAccess.open(path, FileAccess.READ)
	if file == null:
		return {}
	var text := file.get_as_text()
	file.close()
	var parser := JSON.new()
	if parser.parse(text) != OK:
		return {}
	var parsed: Variant = parser.data
	return parsed if parsed is Dictionary else {}


func _normalize_event(raw_event: Variant) -> Dictionary:
	if not raw_event is Dictionary:
		return {}
	var raw: Dictionary = raw_event
	if String(raw.get("type", "")) != "stage_result":
		return {}
	var mode := String(raw.get("mode", ""))
	mode = String(LEGACY_MODE_ALIASES.get(mode, mode))
	var outcome := String(raw.get("outcome", ""))
	if not mode in ALLOWED_MODES or not outcome in ALLOWED_OUTCOMES:
		return {}
	return {
		"type": "stage_result",
		"mode": mode,
		"stage": clampi(int(raw.get("stage", 1)), 1, 999),
		"difficulty": clampi(int(raw.get("difficulty", 1)), 0, 2),
		"outcome": outcome,
		"duration_ms": clampi(int(raw.get("duration_ms", 0)), 0, 600000),
		"hits": clampi(int(raw.get("hits", 0)), 0, 9999),
		"perfects": clampi(int(raw.get("perfects", 0)), 0, 9999),
		"deaths": clampi(int(raw.get("deaths", 0)), 0, 9999),
		"boosts": clampi(int(raw.get("boosts", 0)), 0, 9999),
	}
