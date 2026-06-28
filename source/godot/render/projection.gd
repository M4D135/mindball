## Projection.gd — port de render/projection.ts + render/viewport.ts.
## Projection perspective à un point de fuite + « frame visible élastique » (cover, jamais de bandes
## noires, jamais un trou rogné). Pur calcul (statique).
## (pas de class_name : "Projection" est un type built-in Godot — accès via preload uniquement.)
extends RefCounted

const C := preload("res://core/constants.gd")

const HUD_BAND := 72.0
const HOLE_HALF_X := 214.0
const HOLE_HALF_Y := 320.0

## project(x,y,zr,vt) -> {sx,sy,scale}. vt = {cx,cy,view}.
static func project(x: float, y: float, zr: float, vt: Dictionary) -> Dictionary:
	var persp := C.FOCAL / (C.FOCAL + maxf(zr, 0.0))
	var s: float = persp * vt["view"]
	return {"sx": vt["cx"] + x * s, "sy": vt["cy"] + y * s, "scale": s}

## compute_viewport(w,h,portrait,hudTop,hudBot) -> {cx,cy,view,rhw,rhh,hudTop,hudBot}.
static func compute_viewport(w: float, h: float, portrait: bool, hudTop := 0.0, hudBot := 0.0) -> Dictionary:
	var availW := w
	var availH := maxf(1.0, h - hudTop - hudBot)
	var cy := hudTop + availH / 2.0
	if portrait:
		var view := maxf(availW / (2.0 * C.HALF_W), availH / (2.0 * C.HALF_H))
		view = minf(view, minf(availW / (2.0 * HOLE_HALF_X), availH / (2.0 * HOLE_HALF_Y)))
		return {"cx": w / 2.0, "cy": cy, "view": view, "rhw": availW / (2.0 * view), "rhh": availH / (2.0 * view), "hudTop": hudTop, "hudBot": hudBot}
	var view2 := maxf(availW / (2.0 * C.HALF_W), availH / (2.0 * C.HALF_H))
	return {"cx": w / 2.0, "cy": cy, "view": view2, "rhw": availW / (2.0 * view2), "rhh": availH / (2.0 * view2), "hudTop": hudTop, "hudBot": hudBot}
