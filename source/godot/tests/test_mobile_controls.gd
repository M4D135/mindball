extends SceneTree

const MobileControls := preload("res://platform/mobile_controls.gd")
const C := preload("res://core/constants.gd")

var failures := 0


func check(condition: bool, label: String) -> void:
	if not condition:
		failures += 1
		print("❌ ", label)


func _init() -> void:
	check(MobileControls.normalize_mode("SIMPLE") == "simple", "normalise simple")
	check(MobileControls.normalize_mode("classic") == "classic", "normalise classic")
	check(MobileControls.normalize_mode("inconnu") == "simple", "fallback simple")
	check(MobileControls.is_double_tap(1200, 900), "double tap dans la fenêtre")
	check(not MobileControls.is_double_tap(1400, 900), "double tap hors fenêtre")

	var simple_idle: Dictionary = MobileControls.drive("simple", true, "ready", 1, 0.0, C.FAST_FACTOR)
	check(not simple_idle.advance and simple_idle.throttle == 0.0, "simple n'avance pas avant le jeu")
	var simple_cruise: Dictionary = MobileControls.drive("simple", true, "playing", 0, 0.0, C.FAST_FACTOR)
	check(simple_cruise.advance and not simple_cruise.fast and simple_cruise.throttle == 1.0, "simple avance automatique")
	var simple_boost: Dictionary = MobileControls.drive("simple", true, "playing", 1, 0.4, C.FAST_FACTOR)
	check(simple_boost.advance and simple_boost.fast and simple_boost.throttle == C.FAST_FACTOR, "simple boost impulsionnel")
	var no_touch_device: Dictionary = MobileControls.drive("simple", false, "playing", 0, 1.0, C.FAST_FACTOR)
	check(not no_touch_device.advance, "desktop non tactile inchangé")

	var classic_one: Dictionary = MobileControls.drive("classic", true, "playing", 1, 0.0, C.FAST_FACTOR)
	check(not classic_one.advance, "classic un doigt vise seulement")
	var classic_two: Dictionary = MobileControls.drive("classic", true, "playing", 2, 0.0, C.FAST_FACTOR)
	check(classic_two.advance and not classic_two.fast and classic_two.throttle == 1.0, "classic deux doigts avance")
	var classic_three: Dictionary = MobileControls.drive("classic", true, "playing", 3, 0.0, C.FAST_FACTOR)
	check(classic_three.advance and classic_three.fast and classic_three.throttle == C.FAST_FACTOR, "classic trois doigts boost")

	if failures == 0:
		print("✅ mobile controls: simple/classic + boost + desktop isolation")
		quit(0)
	else:
		print("❌ mobile controls: %d échec(s)" % failures)
		quit(1)
