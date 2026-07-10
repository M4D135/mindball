## Test headless du contrat palette daltonienne + taille HUD.
extends SceneTree

const A11y := preload("res://platform/accessibility.gd")

var failures := 0


func check(condition: bool, label: String) -> void:
	if not condition:
		failures += 1
		printerr("❌ ", label)


func _init() -> void:
	check(A11y.normalize_color_mode("cassé") == A11y.COLOR_STANDARD, "palette invalide -> standard")
	check(A11y.normalize_color_mode("daltonien") == A11y.COLOR_ASSIST, "alias palette assistée")
	check(A11y.normalize_hud_size("125") == A11y.HUD_LARGE, "alias HUD grand")
	check(is_equal_approx(A11y.hud_factor(A11y.HUD_NORMAL), 1.0), "HUD normal 100 %")
	check(A11y.hud_factor(A11y.HUD_LARGE) >= 1.20, "HUD grand >= 120 %")

	var danger := A11y.danger_color(A11y.COLOR_ASSIST)
	var life := A11y.powerup_color("life", A11y.COLOR_ASSIST)
	var fast := A11y.powerup_color("fast", A11y.COLOR_ASSIST)
	var danger_v := Vector3(danger.r, danger.g, danger.b)
	var life_v := Vector3(life.r, life.g, life.b)
	var fast_v := Vector3(fast.r, fast.g, fast.b)
	check(danger_v.distance_to(life_v) > 0.45, "danger distinct du bonus vie")
	check(fast_v.distance_to(life_v) > 0.45, "boost rapide distinct du bonus vie")
	for kind in ["life", "bigger", "smaller", "twin", "glue", "slow", "multi", "pierce", "shield", "x2", "fast", "fog"]:
		check(A11y.powerup_color(kind, A11y.COLOR_ASSIST).get_luminance() >= 0.28, "bonus %s lisible" % kind)

	if failures == 0:
		print("✅ ACCESSIBILITÉ: palette assistée + HUD 100/124 %")
		quit(0)
	else:
		print("❌ ACCESSIBILITÉ: %d échec(s)" % failures)
		quit(1)
