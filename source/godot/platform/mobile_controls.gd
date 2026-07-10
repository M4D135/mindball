## MobileControls — politique tactile pure, testable sans scène ni périphérique.
## Le mode SIMPLE vise le mobile commercial : avance automatique après le lancer,
## raquette à un doigt, boost impulsionnel. CLASSIC conserve les gestes 2/3 doigts.
class_name MobileControls
extends RefCounted

const MODE_SIMPLE := "simple"
const MODE_CLASSIC := "classic"
const BOOST_SECONDS := 0.85
const DOUBLE_TAP_MS := 360


static func normalize_mode(value: Variant, fallback := MODE_SIMPLE) -> String:
	var mode := String(value).to_lower()
	if mode == MODE_SIMPLE or mode == MODE_CLASSIC:
		return mode
	return fallback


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
		return {
			"advance": true,
			"fast": boosted,
			"throttle": fast_factor if boosted else 1.0,
		}
	var classic_fast := touch_count >= 3
	var classic_advance := touch_count >= 2
	return {
		"advance": classic_advance,
		"fast": classic_fast,
		"throttle": (fast_factor if classic_fast else 1.0) if classic_advance else 0.0,
	}
