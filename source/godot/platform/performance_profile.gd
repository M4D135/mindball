## Sélection déterministe du profil de rendu au premier lancement.
## Le Web tactile est volontairement prudent : le navigateur expose rarement le modèle exact,
## donc un appareil inconnu démarre en FLUIDE et le joueur peut toujours choisir QUALITÉ.
class_name RicocheyPerformanceProfile
extends RefCounted

const WEAK := 0
const STRONG := 1

static func _first_number_after(text: String, marker: String) -> int:
	var position := text.find(marker)
	if position < 0:
		return -1
	position += marker.length()
	var digits := ""
	while position < text.length():
		var character := text.substr(position, 1)
		if character >= "0" and character <= "9":
			digits += character
		elif digits != "":
			break
		position += 1
	return int(digits) if digits != "" else -1

static func _contains_any(text: String, words: Array[String]) -> bool:
	for word in words:
		if text.find(word) >= 0:
			return true
	return false

static func apple_quality(profile: String) -> int:
	var normalized := profile.to_lower()
	var iphone_major := _first_number_after(normalized, "iphone")
	var ipad_major := _first_number_after(normalized, "ipad")
	var chip_a := _first_number_after(normalized, "a")
	if _contains_any(normalized, ["pro max", "m1", "m2", "m3", "m4", "m5", "a17", "a18", "a19"]):
		return STRONG
	if iphone_major >= 15 or ipad_major >= 13 or chip_a >= 16:
		return STRONG
	return WEAK

static func _known_high_end(profile: String) -> bool:
	var normalized := profile.to_lower()
	if apple_quality(normalized) == STRONG:
		return true
	return _contains_any(normalized, [
		"pixel 8", "pixel 9", "pixel 10", "s23", "s24", "s25", "s26",
		"snapdragon 8", "dimensity 9", "xperia 1", "oneplus 12", "oneplus 13",
	])

static func choose(os_name: String, is_web: bool, touch_capable: bool, profile: String) -> int:
	if os_name == "iOS":
		return apple_quality(profile)
	if is_web:
		if touch_capable:
			return STRONG if _known_high_end(profile) else WEAK
		return STRONG
	if os_name == "Android":
		return STRONG if _known_high_end(profile) else WEAK
	return STRONG
