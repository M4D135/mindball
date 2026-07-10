## Médailles de stage : seuils, pénalité de mort, packing et meilleur record par axe.
extends SceneTree

const Medals := preload("res://core/performance_medals.gd")

var _ok := true


func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  ✗ %s" % message)


func _initialize() -> void:
	_check(Medals.time_rank(40000, 100000) == Medals.GOLD, "temps 40 % = or")
	_check(Medals.time_rank(70000, 100000) == Medals.SILVER, "temps 70 % = argent")
	_check(Medals.time_rank(90000, 100000) == Medals.BRONZE, "temps 90 % = bronze")
	_check(Medals.precision_rank(5, 2) == Medals.GOLD, "2 perfect / 5 = or")
	_check(Medals.precision_rank(8, 1) == Medals.SILVER, "un perfect = argent")
	_check(Medals.precision_rank(8, 0) == Medals.BRONZE, "stage fini sans perfect = bronze")
	_check(Medals.rebound_rank(1, 6) == Medals.GOLD, "stage 1, six ricochets = or")
	_check(Medals.rebound_rank(1, 12) == Medals.SILVER, "stage 1, douze ricochets = argent")
	_check(Medals.rebound_rank(1, 20) == Medals.BRONZE, "stage 1, vingt ricochets = bronze")

	var clean := Medals.evaluate(4, 40000, 100000, 5, 2, 6, 0)
	_check(int(clean["points"]) == 9, "run propre = 9 points or")
	var one_death := Medals.evaluate(4, 40000, 100000, 5, 2, 6, 1)
	_check(int(one_death["points"]) == 6, "une mort plafonne tout à argent")
	var two_deaths := Medals.evaluate(4, 40000, 100000, 5, 2, 6, 2)
	_check(int(two_deaths["points"]) == 3, "deux morts plafonnent tout à bronze")

	var packed := Medals.pack(Medals.GOLD, Medals.BRONZE, Medals.SILVER)
	var unpacked := Medals.unpack(packed)
	_check(int(unpacked["time"]) == Medals.GOLD, "pack temps")
	_check(int(unpacked["precision"]) == Medals.BRONZE, "pack précision")
	_check(int(unpacked["rebounds"]) == Medals.SILVER, "pack ricochets")
	var improved := Medals.best(packed, Medals.pack(Medals.SILVER, Medals.GOLD, Medals.BRONZE))
	_check(Medals.points(improved) == 8, "best fusionne chaque axe, jamais le code brut")
	_check(Medals.record_key("triche", -9) == "generated:1", "clé hostile normalisée")

	if _ok:
		print("✅ PERFORMANCE MEDALS: temps + précision + ricochets")
	else:
		printerr("❌ PERFORMANCE MEDALS FAIL")
	quit(0 if _ok else 1)
