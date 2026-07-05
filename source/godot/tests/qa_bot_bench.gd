## BANC DE MESURE DU BOT DÉMO : stage atteint + morts + stalls sur un budget de steps fixe,
## en procédural (3 graines) ET sur un pack éditeur exigeant (portes cycliques, formes, aimants).
## Sert à COMPARER avant/après une amélioration de l'IA (pas un test rouge/vert).
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const InputState := preload("res://core/input_state.gd")
const DemoBot := preload("res://core/demo_bot.gd")

const STEPS := 50000   # ~7 min de jeu simulé

func _bench_proc(seed_text: String) -> void:
	var g := Game.new()
	g.set_seed(seed_text)
	g.infiniteLives = true
	g.start_game(1, 0.0)
	_run(g, "proc[%s]" % seed_text)

func _bench_editor() -> void:
	var g := Game.new()
	g.set_seed("BENCH")
	g.infiniteLives = true
	g.start_game(1, 0.0)
	g.set_editor_pack(EditorLevel.normalize_pack({"levels": [{
		"span": 14400.0,
		"gates": [
			{"id": "g1", "z": 1600.0, "thick": 200.0, "holes": [{"x": -220.0, "y": -300.0, "w": 220.0, "h": 220.0, "shape": "round"}]},
			{"id": "g2", "z": 3600.0, "holes": [{"x": 150.0, "y": 250.0, "w": 240.0, "h": 240.0, "shape": "triangle", "mode": "porte", "open_t": 1.6, "close_t": 1.2, "trans_t": 0.4}]},
			{"id": "g3", "z": 5800.0, "holes": [
				{"x": -240.0, "y": -350.0, "w": 190.0, "h": 190.0},
				{"x": 240.0, "y": 350.0, "w": 190.0, "h": 190.0, "mode": "elevator", "period": 2.6, "amp": 300.0},
			]},
			{"id": "g4", "z": 8200.0, "thick": 300.0, "holes": [{"x": 0.0, "y": 0.0, "w": 260.0, "h": 200.0, "rot": 40.0}]},
			{"id": "g5", "z": 11000.0, "holes": [{"x": -200.0, "y": 300.0, "w": 210.0, "h": 210.0, "shape": "losange"}]},
		],
		"obstacles": [
			{"id": "o1", "z": 2600.0, "x": 0.0, "y": 0.0, "w": 360.0, "h": 300.0, "d": 220.0, "cube": true},
			{"id": "o2", "z": 4700.0, "x": -150.0, "y": 100.0, "w": 300.0, "h": 260.0, "d": 120.0, "mode": "move_ab", "x2": 200.0, "y2": -200.0, "travel_t": 2.2, "pause_t": 0.3},
			{"id": "o3", "z": 7000.0, "x": 100.0, "y": -200.0, "w": 280.0, "h": 280.0, "d": 280.0, "shape": "sphere"},
		],
		"magnets": [
			{"id": "m1", "z": 2200.0, "x": 300.0, "y": -300.0, "zr": 480.0, "strength": 1100.0},
			{"id": "m2", "z": 9500.0, "x": -320.0, "y": 320.0, "zr": 520.0, "strength": 1300.0},
		],
		"finishes": [{"id": "f", "z": 13800.0}],
	}]}))
	g.editor_rebuild()
	_run(g, "editor[dur]")

func _run(g: Game, label: String) -> void:
	var inp := InputState.new()
	var deaths := 0
	var prevBalls := g.balls.size()
	var lastPZ := 0.0
	var stallT := 0.0
	var maxStall := 0.0
	var won := false
	DemoBot.human_speed = true
	DemoBot.PAD_HUMAN_SPEED = 2200.0
	DemoBot.avoid_obstacles = true
	for i in range(STEPS):
		DemoBot.demo_input(g, inp)
		g.step(C.FIXED_DT, inp)
		for ev in g.events:
			if String(ev.get("type", "")) == "lose":
				deaths += 1
		g.events.clear()
		if g.playerZ > lastPZ + 3.0:
			lastPZ = g.playerZ
			stallT = 0.0
		else:
			stallT += C.FIXED_DT
			maxStall = maxf(maxStall, stallT)
		if String(g.status) == "win":
			won = true
			break
		if String(g.status) == "gameover":
			g.start_game(1, 0.0)
	DemoBot.human_speed = false
	DemoBot.PAD_HUMAN_SPEED = 2600.0
	print("BENCH %s => stage=%d pZ=%.0f morts=%d maxStall=%.1fs %s" % [label, g.stage(), g.playerZ, deaths, maxStall, "WIN" if won else ""])

func _initialize() -> void:
	_bench_proc("RICOCHEY")
	_bench_proc("AMIGA1985")
	_bench_editor()
	quit(0)
