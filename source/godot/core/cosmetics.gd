## Adaptateur visuel pur des skins de Progression.
## Les cosmétiques ne modifient jamais la collision, la vitesse ou le score : ils teintent
## légèrement le chrome, la traînée et la raquette, puis choisissent le timbre de rebond.
class_name Cosmetics
extends RefCounted

const Progression := preload("res://core/progression.gd")

const KIND_BALL := "ball"
const KIND_PADDLE := "paddle"
const KINDS := [KIND_BALL, KIND_PADDLE]


static func catalog(kind: String) -> Array:
	if kind == KIND_BALL:
		return Progression.BALL_SKINS
	if kind == KIND_PADDLE:
		return Progression.PADDLE_SKINS
	return []


static func skin(kind: String, index: int) -> Dictionary:
	var items := catalog(kind)
	if index < 0 or index >= items.size() or not (items[index] is Dictionary):
		return {}
	return items[index]


static func equipped_index(profile: Dictionary, kind: String) -> int:
	var items := catalog(kind)
	if items.is_empty():
		return 0
	var key := "ballSkin" if kind == KIND_BALL else "paddleSkin"
	return clampi(int(profile.get(key, 0)), 0, items.size() - 1)


static func owned(profile: Dictionary, kind: String, index: int) -> bool:
	if skin(kind, index).is_empty():
		return false
	var key := "ownedBall" if kind == KIND_BALL else "ownedPaddle"
	var value = profile.get(key, [0])
	return value is Array and (value as Array).has(index)


## Prochain objectif déterministe : style non acquis le moins cher, avec sa progression.
## Les égalités gardent l'ordre du catalogue pour ne jamais faire sauter la cible entre deux frames.
static func next_goal(profile: Dictionary) -> Dictionary:
	var best: Dictionary = {}
	for kind in KINDS:
		for index in range(catalog(kind).size()):
			if owned(profile, kind, index):
				continue
			var data := skin(kind, index)
			var price := maxi(1, int(data.get("price", 0)))
			if best.is_empty() or price < int(best.get("price", Progression.MAX_CURRENCY)):
				best = {
					"kind": kind,
					"index": index,
					"name": String(data.get("name", "STYLE")),
					"price": price,
				}
	if best.is_empty():
		return {}
	var shards := clampi(int(profile.get("shards", 0)), 0, Progression.MAX_CURRENCY)
	var target := int(best["price"])
	best["shards"] = shards
	best["remaining"] = maxi(0, target - shards)
	best["affordable"] = shards >= target
	best["progress"] = clampf(float(shards) / float(target), 0.0, 1.0)
	return best


static func color(kind: String, index: int) -> Color:
	var data := skin(kind, index)
	var raw = data.get("color", [255, 255, 255])
	if not (raw is Array) or (raw as Array).size() < 3:
		return Color.WHITE
	var channels := raw as Array
	return Color(
		clampf(float(channels[0]) / 255.0, 0.0, 1.0),
		clampf(float(channels[1]) / 255.0, 0.0, 1.0),
		clampf(float(channels[2]) / 255.0, 0.0, 1.0)
	)


static func material(profile: Dictionary, kind: String) -> String:
	var data := skin(kind, equipped_index(profile, kind))
	return String(data.get("material", "iron")) if not data.is_empty() else "iron"


## Garde le miroir et les vrais reflets du tunnel : un skin est un traitement de surface,
## pas une texture opaque qui effacerait l'identité visuelle de Ricochey.
static func ball_appearance(profile: Dictionary, disco := false) -> Dictionary:
	var index := equipped_index(profile, KIND_BALL)
	var base := Color(0.96, 0.97, 1.0)
	var tint := color(KIND_BALL, index)
	var roughness_by_material := {
		"iron": 0.0,
		"gold": 0.055,
		"wood": 0.16,
		"glass": 0.025,
		"plasma": 0.075,
	}
	var material_name := material(profile, KIND_BALL)
	var roughness := float(roughness_by_material.get(material_name, 0.04))
	if disco:
		roughness = maxf(roughness, 0.14)
	return {
		"albedo": base if index == 0 else base.lerp(tint, 0.46),
		"metallic": 1.0,
		"roughness": roughness,
		"material": material_name,
	}


static func paddle_color(profile: Dictionary, theme_color: Color) -> Color:
	var index := equipped_index(profile, KIND_PADDLE)
	if index == 0:
		return theme_color
	return theme_color.lerp(color(KIND_PADDLE, index), 0.78)


static func trail_color(profile: Dictionary, stage_color: Color) -> Color:
	var index := equipped_index(profile, KIND_BALL)
	if index == 0:
		return stage_color
	return stage_color.lerp(color(KIND_BALL, index), 0.68)
