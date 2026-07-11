## Diagnostic ponctuel : classe les passages de l'Épisode 1 par marge réelle.
## Contrairement à l'ancien audit booléen, on mesure la tolérance de visée autour
## du centre de passage et la capacité de la raquette à atteindre ce centre.
extends SceneTree

const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const OfficialLevels := preload("res://core/official_levels.gd")

const SAMPLE_TIMES := [0.0, 0.35, 0.7, 1.2, 1.8, 2.6, 3.5, 4.7, 6.1, 7.4]


func _clearance(op: Dictionary, center: Vector2) -> float:
	var low := 0.0
	var high := 320.0
	for _step in range(18):
		var middle := (low + high) * 0.5
		if Level.opening_admits(op, center.x, center.y, middle):
			low = middle
		else:
			high = middle
	return low


func _initialize() -> void:
	var dims := {"HALF_W": float(C.HALF_W_PORTRAIT), "HALF_H": float(C.HALF_H_PORTRAIT)}
	var pack := EditorLevel.normalize_pack(OfficialLevels.pack())
	var rows: Array[Dictionary] = []
	var level_base := 0.0
	for level_index in range((pack.get("levels", []) as Array).size()):
		var level: Dictionary = (pack.get("levels", []) as Array)[level_index]
		var chunk := EditorLevel.level_to_chunk(level, level_index, dims, level_base)
		for gate in chunk.get("gates", []):
			if String(gate.get("kind", "")) == "multi":
				continue
			var best_clearance := 0.0
			var best_reach := -INF
			var best_center := Vector2.ZERO
			var best_shape := ""
			for sample_time in SAMPLE_TIMES:
				for opening in Level.gate_openings(gate, float(sample_time), dims):
					var center := Level.opening_pass_center(opening)
					var clearance := _clearance(opening, center)
					var reach := minf(
						float(C.HALF_W_PORTRAIT) - C.PADDLE_W * 0.5 - absf(center.x),
						float(C.HALF_H_PORTRAIT) - C.PADDLE_H * 0.5 - absf(center.y)
					)
					if minf(clearance, C.BALL_R + maxf(0.0, reach)) > minf(best_clearance, C.BALL_R + maxf(0.0, best_reach)):
						best_clearance = clearance
						best_reach = reach
						best_center = center
						best_shape = String(opening.get("shape", "rect"))
			rows.append({
				"level": level_index + 1,
				"gate_z": float(gate.get("z", 0.0)) - level_base,
				"shape": best_shape,
				"clearance": best_clearance,
				"aim_margin": best_clearance - C.BALL_R,
				"reach_margin": best_reach,
				"center": best_center,
			})
		level_base += float(level.get("span", C.STAGE_SPAN))
	rows.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		return minf(float(a["aim_margin"]), float(a["reach_margin"])) < minf(float(b["aim_margin"]), float(b["reach_margin"])))
	for index in range(mini(30, rows.size())):
		var row: Dictionary = rows[index]
		print("PASSAGE L%02d z=%6.0f %-8s aim=%6.1f reach=%6.1f center=(%6.1f,%6.1f)" % [
			int(row["level"]), float(row["gate_z"]), String(row["shape"]),
			float(row["aim_margin"]), float(row["reach_margin"]),
			(row["center"] as Vector2).x, (row["center"] as Vector2).y,
		])
	quit(0)
