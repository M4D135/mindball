## AccessibilitySettings — contrat pur des réglages visuels portables.
## La palette assistée reprend des teintes bleu/orange/jaune/magenta lisibles sans dépendre du rouge/vert.
class_name AccessibilitySettings
extends RefCounted

const COLOR_STANDARD := "standard"
const COLOR_ASSIST := "assist"
const HUD_NORMAL := "normal"
const HUD_LARGE := "large"


static func normalize_color_mode(value: Variant) -> String:
	var mode := String(value).to_lower()
	return COLOR_ASSIST if mode in [COLOR_ASSIST, "dalton", "daltonien", "colorblind"] else COLOR_STANDARD


static func normalize_hud_size(value: Variant) -> String:
	var size := String(value).to_lower()
	return HUD_LARGE if size in [HUD_LARGE, "grand", "large", "125"] else HUD_NORMAL


static func hud_factor(value: Variant) -> float:
	return 1.24 if normalize_hud_size(value) == HUD_LARGE else 1.0


static func danger_color(color_mode: Variant) -> Color:
	if normalize_color_mode(color_mode) == COLOR_ASSIST:
		return Color("ff9f1c")
	return Color(1.0, 0.18, 0.12)


static func powerup_color(kind: Variant, color_mode: Variant) -> Color:
	var key := String(kind)
	if normalize_color_mode(color_mode) == COLOR_ASSIST:
		match key:
			"life": return Color("56b4e9")
			"bigger": return Color("e69f00")
			"smaller": return Color("cc79a7")
			"twin": return Color("f0e442")
			"glue": return Color("ffffff")
			"slow": return Color("0072b2")
			"multi": return Color("00d6a3")
			"pierce": return Color("e879c6")
			"shield": return Color("7fdbff")
			"x2": return Color("ffd166")
			"fast": return Color("ff7f0e")
			"fog": return Color("b5b5c8")
		return Color("56b4e9")
	match key:
		"life": return Color(0.3, 1.0, 0.4)
		"bigger": return Color(0.4, 0.9, 1.0)
		"smaller": return Color(1.0, 0.55, 0.25)
		"twin": return Color(1.0, 0.72, 0.35)
		"glue": return Color(0.9, 0.8, 0.3)
		"slow": return Color(0.5, 0.7, 1.0)
		"multi": return Color(0.6, 1.0, 0.7)
		"pierce": return Color(1.0, 0.6, 1.0)
		"shield": return Color(0.7, 0.9, 1.0)
		"x2": return Color(1.0, 0.9, 0.3)
		"fast": return Color(1.0, 0.4, 0.3)
		"fog": return Color(0.6, 0.5, 0.6)
	return Color(0.5, 1.0, 0.6)
