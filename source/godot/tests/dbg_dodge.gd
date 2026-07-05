extends SceneTree
const Game := preload("res://core/game.gd")
const C := preload("res://core/constants.gd")
const DemoBot := preload("res://core/demo_bot.gd")
func _initialize():
	var g := Game.new()
	g.start_game(1, 0.0)
	g.infiniteLives = true
	var inp = g.make_input() if g.has_method("make_input") else null
	# fabrique un input dict/objet comme le test
	var GI = load("res://core/game.gd")
	var changes := 0
	var fires := 0
	for i in range(4000):
		var input = _mk()
		DemoBot.demo_input(g, input)
		g.step(C.FIXED_DT, input)
		if i % 500 == 0:
			print("step %d stage=%d playerZ=%.0f gates=%d obs=%d ballz=%.0f" % [i, g.stage(), g.playerZ, g.gates.size(), g.obstacles.size(), (g.balls[0].z if g.balls.size()>0 else -1)])
	print("FINAL stage=%d playerZ=%.0f" % [g.stage(), g.playerZ])
	# liste des obstacles solides du stage 1
	var solids := 0
	for o in g.obstacles:
		if o.get("hp") == null and o.get("boss") == null and String(o.get("kind",""))!="bumper":
			solids += 1
			if solids <= 6:
				print("  SOLID z=%.0f x=%.0f y=%.0f w=%.0f h=%.0f kind=%s" % [o["z"], o["x"], o["y"], o["w"], o["h"], str(o.get("kind"))])
	print("solids near=%d" % solids)
	quit()
func _mk():
	var d = {}
	# reproduire l'objet input attendu par demo_input : champs settés dans demo_input
	return _Inp.new()
class _Inp:
	var launch=false
	var restart=false
	var menuStart=0
	var pauseToggle=false
	var quit=false
	var muteToggle=false
	var advance=true
	var advanceFast=false
	var throttle=1.0
	var paddleX=0.0
	var paddleY=0.0
