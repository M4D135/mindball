## Garde-fou de sélection automatique FLUIDE/QUALITÉ au premier lancement.
extends SceneTree

const Profile := preload("res://platform/performance_profile.gd")

var _ok := true

func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  ✗ %s" % message)

func _initialize() -> void:
	_check(Profile.choose("Web", true, false, "navigateur générique") == Profile.STRONG, "Web desktop reste en QUALITÉ")
	_check(Profile.choose("Web", true, true, "navigateur générique") == Profile.WEAK, "Web tactile inconnu démarre en FLUIDE")
	_check(Profile.choose("Web", true, true, "Apple M2") == Profile.STRONG, "iPad/Mac M2 identifié peut rester en QUALITÉ")
	_check(Profile.choose("iOS", false, true, "iPhone12,1") == Profile.WEAK, "ancien iPhone reste en FLUIDE")
	_check(Profile.choose("iOS", false, true, "iPhone15,2") == Profile.STRONG, "iPhone récent identifié passe en QUALITÉ")
	_check(Profile.choose("iOS", false, true, "iPad13,4") == Profile.STRONG, "iPad récent identifié passe en QUALITÉ")
	_check(Profile.choose("Android", false, true, "Android générique") == Profile.WEAK, "Android inconnu démarre en FLUIDE")
	_check(Profile.choose("Android", false, true, "Samsung S24 Snapdragon 8") == Profile.STRONG, "Android haut de gamme identifié passe en QUALITÉ")
	_check(Profile.choose("Windows", false, false, "PC") == Profile.STRONG, "desktop natif reste en QUALITÉ")
	print("✅ PERFORMANCE PROFILE OK" if _ok else "❌ PERFORMANCE PROFILE FAIL")
	quit(0 if _ok else 1)
