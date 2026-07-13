## MobileControls — politique tactile pure, testable sans scène ni périphérique.
## Le mode SIMPLE regroupe visée et avance sur le doigt maintenu, sans mouvement
## automatique. CLASSIC conserve les gestes précis à 1/2/3 doigts et reste le défaut.
class_name MobileControls
extends RefCounted

const MODE_SIMPLE := "simple"
const MODE_CLASSIC := "classic"
const SETTINGS_VERSION := 2
const BOOST_SECONDS := 0.85
const DOUBLE_TAP_MS := 360


static func normalize_mode(value: Variant, fallback := MODE_CLASSIC) -> String:
	var mode := String(value).to_lower()
	if mode == MODE_SIMPLE or mode == MODE_CLASSIC:
		return mode
	return fallback


static func mode_from_settings(settings: Dictionary) -> String:
	# Avant la version 2, SIMPLE était injecté par défaut et avançait tout seul. On
	# migre donc ces réglages vers CLASSIC ; un choix SIMPLE effectué ensuite porte
	# explicitement la nouvelle version et reste mémorisé.
	if int(settings.get("touch_controls_version", 0)) < SETTINGS_VERSION:
		return MODE_CLASSIC
	return normalize_mode(settings.get("touch_controls", MODE_CLASSIC))


static func is_double_tap(now_ms: int, previous_ms: int) -> bool:
	if previous_ms < 0 or now_ms < previous_ms:
		return false
	return now_ms - previous_ms <= DOUBLE_TAP_MS


static func drive(mode: String, touch_mode: bool, status: String, touch_count: int, boost_time: float, fast_factor: float) -> Dictionary:
	var normalized := normalize_mode(mode)
	var active := touch_mode and status == "playing"
	if not active:
		return {"advance": false, "fast": false, "throttle": 0.0}
	if normalized == MODE_SIMPLE:
		var boosted := boost_time > 0.0 or touch_count >= 2
		var advancing := touch_count >= 1 or boosted
		return {
			"advance": advancing,
			"fast": boosted and advancing,
			"throttle": (fast_factor if boosted else 1.0) if advancing else 0.0,
		}
	var classic_fast := touch_count >= 3
	var classic_advance := touch_count >= 2
	return {
		"advance": classic_advance,
		"fast": classic_fast,
		"throttle": (fast_factor if classic_fast else 1.0) if classic_advance else 0.0,
	}
