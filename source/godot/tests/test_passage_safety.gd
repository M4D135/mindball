## Chaque ouverture visible de l'Épisode 1 doit être confortable individuellement.
## Un autre grand trou sur le même mur ne doit plus masquer un petit triangle trompeur.
extends SceneTree

const PassageSafety := preload("res://core/passage_safety.gd")
const OfficialLevels := preload("res://core/official_levels.gd")

var _ok := true


func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  FAIL " + message)


func _initialize() -> void:
	var pack := OfficialLevels.pack()
	var openings := 0
	var triangles := 0
	var sliders := 0
	for level_index in range((pack.get("levels", []) as Array).size()):
		var level: Dictionary = (pack.get("levels", []) as Array)[level_index]
		for gate in level.get("gates", []):
			for hole in (gate as Dictionary).get("holes", []):
				openings += 1
				var opening := PassageSafety.opening_from_hole(hole as Dictionary)
				var verdict := PassageSafety.evaluate(opening)
				var label := "L%02d %s %s" % [level_index + 1, String((gate as Dictionary).get("id", "gate")), String((hole as Dictionary).get("shape", "rect"))]
				_check(bool(verdict.get("aim_safe", false)), "%s garde %d px de tolérance" % [label, int(PassageSafety.AIM_MARGIN)])
				_check(float(verdict.get("reach_x", 0.0)) >= PassageSafety.REACH_MARGIN - 0.01, "%s atteignable horizontalement" % label)
				_check(float(verdict.get("reach_y", 0.0)) >= PassageSafety.REACH_MARGIN - 0.01, "%s n'est pas à ras du sol/plafond" % label)
				if String((hole as Dictionary).get("shape", "")) == "triangle":
					triangles += 1
					_check(float((hole as Dictionary).get("w", 0.0)) >= PassageSafety.TRIANGLE_MIN_WIDTH, "%s triangle assez large" % label)
					_check(float((hole as Dictionary).get("h", 0.0)) >= PassageSafety.TRIANGLE_MIN_HEIGHT, "%s triangle assez haut" % label)
				if String((hole as Dictionary).get("mode", "fixed")) == "slider":
					sliders += 1
					var axis := String((hole as Dictionary).get("axis", "x"))
					var amp := float((hole as Dictionary).get("amp", 0.0))
					for direction in [-1.0, 1.0]:
						var extreme := opening.duplicate(true)
						extreme[axis] = float(extreme[axis]) + direction * amp
						_check(bool(PassageSafety.evaluate(extreme).get("comfortable", false)), "%s slider atteignable à l'extrémité %s" % [label, "-" if direction < 0.0 else "+"])
	_check(openings >= 300, "audit de toutes les ouvertures du pack")
	_check(triangles >= 60, "variété triangulaire conservée")
	_check(sliders >= 20, "audit des ouvertures coulissantes")
	print("✅ PASSAGES: %d ouvertures confortables dont %d triangles et %d sliders" % [openings, triangles, sliders] if _ok else "❌ PASSAGES")
	quit(0 if _ok else 1)
