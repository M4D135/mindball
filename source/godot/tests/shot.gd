## Capture une image du rendu (hors run-tests : le nom ne matche pas test_*.gd).
## Pré-avance la sim à pas fixe (le bot joue) pour atteindre un état riche (murs/obstacles visibles),
## puis sauve un PNG. Validation VISUELLE du renderer.
extends SceneTree

const DemoBot := preload("res://core/demo_bot.gd")
const C := preload("res://core/constants.gd")

var _n := 0
var _scene

func _initialize() -> void:
	_scene = load("res://main.tscn").instantiate()
	get_root().add_child(_scene)
	_scene.demo = true

func _process(_d: float) -> bool:
	_n += 1
	if _n == 2:
		# pré-avance : le bot joue à pas fixe (indépendant du framerate de rendu) pour atteindre
		# un état riche (murs/obstacles visibles). _scene.game existe (après _ready).
		var g = _scene.game
		var inp = _scene.inp
		g.start_game(1, 0.0)   # le boot est en "title" : on démarre explicitement pour la capture
		for i in range(7000):
			DemoBot.demo_input(g, inp)
			g.step(C.FIXED_DT, inp)
			if g.status == "gameover":
				break
		print("pré-avance : stage=%d score=%d balls=%d status=%s" % [g.stage(), g.score, g.balls.size(), g.status])
	if _n == 8:
		var img := get_root().get_texture().get_image()
		if img != null:
			img.save_png("/tmp/ricochey_play.png")
			print("✅ shot saved /tmp/ricochey_play.png (%dx%d) stage=%d" % [img.get_width(), img.get_height(), _scene.game.stage()])
		quit()
	return false
