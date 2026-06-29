## Ball.gd — port de src/core/ball.ts. Bille métallique : position/vélocité 3D (z absolu).
## Rebonds parois x/y gérés ici ; collisions gates/obstacles/raquette = dans Game.
class_name Ball
extends RefCounted

const C := preload("res://core/constants.gd")

var x := 0.0
var y := 0.0
var z := 0.0
var vx := 0.0
var vy := 0.0
var vz := 0.0
var prevZ := 0.0
var _prevX := 0.0   # position X au tick précédent → swept CCD latéral (anti-tunneling obstacles)
var _prevY := 0.0   # idem Y
var spin := 0.0    # EFFET (ping-pong) : courbe vx en vol (décroît)
var spin_y := 0.0  # idem sur y
var stuck := true  # collée à la raquette tant qu'on n'a pas lancé

func reset_on_paddle(px: float, py: float, pz: float) -> void:
	x = px
	y = py
	z = pz
	prevZ = pz
	_prevX = px
	_prevY = py
	vx = 0.0
	vy = 0.0
	vz = 0.0
	spin = 0.0
	spin_y = 0.0
	stuck = true

func launch(lvz: float) -> void:
	if stuck:
		stuck = false
		vx = 0.0
		vy = 0.0
		vz = minf(lvz, C.MAX_VZ)  # bornage de sécurité (plafond MAX_VZ) — no-op aux stages normaux

## Intègre le mouvement + rebonds latéraux/sol/plafond. PAS de mur du fond.
## Dimensions du monde INJECTÉES (hw,hh) — découplé du global C.HALF_W/H ; défaut = dims courantes
## pour rétro-compat. Retourne {x:bool, y:bool} : quelles surfaces ont rebondi (son par surface).
func integrate(dt: float, hw := float(C.HALF_W), hh := float(C.HALF_H)) -> Dictionary:
	prevZ = z
	_prevX = x   # mémorise la position XY d'avant intégration → swept CCD latéral
	_prevY = y
	if spin != 0.0 or spin_y != 0.0:   # EFFET : le spin courbe la trajectoire en vol, puis décroît
		vx = clampf(vx + spin * dt, -C.MAX_SIDE_V, C.MAX_SIDE_V)
		vy = clampf(vy + spin_y * dt, -C.MAX_SIDE_V, C.MAX_SIDE_V)
		spin *= C.SPIN_DECAY
		spin_y *= C.SPIN_DECAY
	x += vx * dt
	y += vy * dt
	z += vz * dt
	var hit := {"x": false, "y": false}
	if x - C.BALL_R < -hw:
		x = -hw + C.BALL_R
		vx = abs(vx)
		hit["x"] = true
	elif x + C.BALL_R > hw:
		x = hw - C.BALL_R
		vx = -abs(vx)
		hit["x"] = true
	if y - C.BALL_R < -hh:
		y = -hh + C.BALL_R
		vy = abs(vy)
		hit["y"] = true
	elif y + C.BALL_R > hh:
		y = hh - C.BALL_R
		vy = -abs(vy)
		hit["y"] = true
	return hit
