## Contrat de confort commun aux packs, au lint de l'éditeur et aux tests.
## « La bille peut mathématiquement passer » ne suffit pas : chaque ouverture
## visible doit garder une tolérance de visée et rester atteignable par la raquette.
class_name PassageSafety
extends RefCounted

const C := preload("res://core/constants.gd")
const Level := preload("res://core/level.gd")

const AIM_MARGIN := 64.0
const REACH_MARGIN := 90.0
const TRIANGLE_MIN_WIDTH := 400.0
const TRIANGLE_MIN_HEIGHT := 360.0
const SLIDER_EDGE_BUFFER := 4.0


static func opening_from_hole(hole: Dictionary) -> Dictionary:
	return {
		"x": float(hole.get("x", 0.0)),
		"y": float(hole.get("y", 0.0)),
		"hw": float(hole.get("w", 0.0)) * 0.5,
		"hh": float(hole.get("h", 0.0)) * 0.5,
		"shape": String(hole.get("shape", "rect")),
		"rot": float(hole.get("rot", 0.0)),
	}


static func evaluate(opening: Dictionary, dims: Dictionary = {}) -> Dictionary:
	var half_w := float(dims.get("HALF_W", C.HALF_W_PORTRAIT))
	var half_h := float(dims.get("HALF_H", C.HALF_H_PORTRAIT))
	var center := Level.opening_pass_center(opening)
	var reach_x := half_w - C.PADDLE_W * 0.5 - absf(center.x)
	var reach_y := half_h - C.PADDLE_H * 0.5 - absf(center.y)
	var aim_safe := Level.opening_admits(opening, center.x, center.y, C.BALL_R + AIM_MARGIN)
	return {
		"comfortable": aim_safe and reach_x >= REACH_MARGIN and reach_y >= REACH_MARGIN,
		"aim_safe": aim_safe,
		"center": center,
		"reach_x": reach_x,
		"reach_y": reach_y,
	}


static func hole_is_comfortable(hole: Dictionary, dims: Dictionary = {}) -> bool:
	var opening := opening_from_hole(hole)
	if not bool(evaluate(opening, dims).get("comfortable", false)):
		return false
	if String(hole.get("mode", "fixed")) != "slider":
		return true
	var axis := String(hole.get("axis", "x"))
	var amp := float(hole.get("amp", 0.0))
	for direction in [-1.0, 1.0]:
		var extreme := opening.duplicate(true)
		extreme[axis] = float(extreme[axis]) + direction * amp
		if not bool(evaluate(extreme, dims).get("comfortable", false)):
			return false
	return true


static func tune_hole(hole: Dictionary, dims: Dictionary = {}) -> Dictionary:
	var out := hole.duplicate(true)
	var half_w := float(dims.get("HALF_W", C.HALF_W_PORTRAIT))
	var half_h := float(dims.get("HALF_H", C.HALF_H_PORTRAIT))
	if String(out.get("shape", "rect")) == "triangle":
		out["w"] = maxf(float(out.get("w", 0.0)), TRIANGLE_MIN_WIDTH)
		out["h"] = maxf(float(out.get("h", 0.0)), TRIANGLE_MIN_HEIGHT)
	for _attempt in range(14):
		var opening := opening_from_hole(out)
		var center := Level.opening_pass_center(opening)
		if Level.opening_admits(opening, center.x, center.y, C.BALL_R + AIM_MARGIN):
			break
		out["w"] = minf(half_w * 2.0, float(out.get("w", 0.0)) * 1.08 + 4.0)
		out["h"] = minf(half_h * 2.0, float(out.get("h", 0.0)) * 1.08 + 4.0)
	var final_opening := opening_from_hole(out)
	var pass_center := Level.opening_pass_center(final_opening)
	var limit_x := maxf(0.0, half_w - C.PADDLE_W * 0.5 - REACH_MARGIN)
	var limit_y := maxf(0.0, half_h - C.PADDLE_H * 0.5 - REACH_MARGIN)
	var reachable := Vector2(clampf(pass_center.x, -limit_x, limit_x), clampf(pass_center.y, -limit_y, limit_y))
	out["x"] = float(out.get("x", 0.0)) + reachable.x - pass_center.x
	out["y"] = float(out.get("y", 0.0)) + reachable.y - pass_center.y
	# Un slider reste ouvert pendant toute sa course : ses deux extrémités doivent
	# donc rester atteignables, pas seulement sa position centrale.
	if String(out.get("mode", "fixed")) == "slider":
		var centered := opening_from_hole(out)
		var centered_pass := Level.opening_pass_center(centered)
		var axis := String(out.get("axis", "x"))
		var travel_limit := limit_y - absf(centered_pass.y) if axis == "y" else limit_x - absf(centered_pass.x)
		out["amp"] = minf(float(out.get("amp", 0.0)), maxf(0.0, travel_limit - SLIDER_EDGE_BUFFER))
	return out
