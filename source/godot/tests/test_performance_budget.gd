## Garde-fou des seuils appliqués par qa_render_profile.gd.
extends SceneTree

const Budget := preload("res://platform/performance_budget.gd")
const Profile := preload("res://platform/performance_profile.gd")

var _ok := true

func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  ✗ %s" % message)

func _initialize() -> void:
	var passing := Budget.evaluate({
		"quality": Profile.WEAK,
		"frame_ms_p99": 16.67,
		"draw_calls_mean": 61,
		"primitives_mean": 5210,
		"video_mem_mb_peak": 185.98,
	})
	_check(bool(passing["pass"]), "mesure Fluide de référence dans le budget")

	var failing := Budget.evaluate({
		"quality": Profile.WEAK,
		"frame_ms_p99": 24.0,
		"draw_calls_mean": 80,
		"primitives_mean": 7000,
		"video_mem_mb_peak": 220.0,
	})
	_check(not bool(failing["pass"]), "dépassement global refusé")
	var reasons: Array = failing["failures"]
	for expected in ["frame_p99", "draw_calls", "weak_primitives", "weak_video_memory"]:
		_check(reasons.has(expected), "cause %s rapportée" % expected)

	var strong := Budget.evaluate({
		"quality": Profile.STRONG,
		"frame_ms_p99": 19.9,
		"draw_calls_mean": 70,
		"primitives_mean": 14000,
		"video_mem_mb_peak": 260.0,
	})
	_check(bool(strong["pass"]), "QUALITÉ n'hérite pas des plafonds géométrie/mémoire de FLUIDE")

	var missing := Budget.evaluate({})
	_check(not bool(missing["pass"]), "échantillon incomplet refusé")

	print("✅ PERFORMANCE BUDGET OK" if _ok else "❌ PERFORMANCE BUDGET FAIL")
	quit(0 if _ok else 1)
