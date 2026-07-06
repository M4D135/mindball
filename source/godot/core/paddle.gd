## Paddle.gd — port de src/core/paddle.ts. Raquette (carré transparent dans le plan x,y).
## Sa profondeur est portée par Game.playerZ. Dimensions du monde INJECTÉES via WorldConfig
## (découplé des globaux C.HALF_W/H — une run = un world figé, géométrie reproductible).
class_name Paddle
extends RefCounted

const C := preload("res://core/constants.gd")
const WorldConfig := preload("res://core/world_config.gd")

var x := 0.0
var y := 0.0
var vx := 0.0   # déplacement depuis le dernier set_from_normalized (≈ vitesse) → LIFT/effet
var vy := 0.0
var halfW := C.PADDLE_W / 2.0
var halfH := C.PADDLE_H / 2.0
var levelScale := 1.0  # rétrécissement progressif (taille EFFECTIVE = halfW·levelScale)
var world: WorldConfig = WorldConfig.portrait()

## Place la raquette depuis une cible normalisée [-1,1]. Le cadre entier reste dans le tunnel.
func set_from_normalized(nx: float, ny: float) -> void:
	var limX := maxf(0.0, world.HALF_W - eff_hw())
	var limY := maxf(0.0, world.HALF_H - eff_hh())
	var ox := x
	var oy := y
	x = clampf(nx * limX, -limX, limX)
	y = clampf(ny * limY, -limY, limY)
	vx = x - ox   # mouvement de la raquette ce frame → lift/effet au contact
	vy = y - oy

## Demi-taille effective unique : rendu = collision = limites. Pas de hitbox cachee.
func eff_half() -> float:
	return minf(minf(world.HALF_W, world.HALF_H), minf(halfW, halfH) * levelScale)

## Demi-tailles EFFECTIVES carrees, bornées à la section du tunnel du world.
func eff_hw() -> float:
	return eff_half()
func eff_hh() -> float:
	return eff_half()

## La raquette couvre-t-elle le point (bx,by) (+ rayon r) ?
func covers(bx: float, by: float, r: float) -> bool:
	return abs(bx - x) <= eff_hw() + r and abs(by - y) <= eff_hh() + r
