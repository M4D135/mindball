extends SceneTree

const MobileControls := preload("res://platform/mobile_controls.gd")
const DesktopControls := preload("res://platform/desktop_controls.gd")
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

	check(DesktopControls.ADVANCE_KEY == KEY_Q, "desktop Q avance")
	check(DesktopControls.BOOST_KEY == KEY_S, "desktop S boost")
	check(DesktopControls.LAYOUT_KEY == KEY_D, "desktop D change la vue")
	check(DesktopControls.ADVANCE_KEY != DesktopControls.BOOST_KEY and DesktopControls.BOOST_KEY != DesktopControls.LAYOUT_KEY, "Q/S/D sans doublon")
	var q_drive := DesktopControls.drive(true, false, false)
	check(bool(q_drive.advance) and not bool(q_drive.fast) and not bool(q_drive.layout), "Q avance sans boost")
	var s_drive := DesktopControls.drive(false, true, false)
	check(bool(s_drive.advance) and bool(s_drive.fast) and not bool(s_drive.layout), "S avance en boost")
	var d_drive := DesktopControls.drive(false, false, true)
	check(not bool(d_drive.advance) and not bool(d_drive.fast) and bool(d_drive.layout), "D ne booste jamais")

	if failures == 0:
		print("✅ controls: mobile simple/classic + desktop Q/S/D")
		quit(0)
	else:
		print("❌ mobile controls: %d échec(s)" % failures)
		quit(1)
