## REPRO headless : le bot démo joue le pack d'ÉDITEUR par défaut (comme l'attract au boot).
## Log playerZ dans le temps + détecte les stalls → localise le mur/obstacle qui coince le bot.
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const InputState := preload("res://core/input_state.gd")

func _initialize() -> void:
	var g := Game.new()
	g.set_world_size(float(C.HALF_W_PORTRAIT), float(C.HALF_H_PORTRAIT))
	g.set_seed("RICOCHEY")
	var use_editor := "--editorpack" in OS.get_cmdline_user_args()
	if use_editor:
		g.set_editor_pack(EditorLevel.default_pack())
		g.editor_rebuild()
	g.start_game(1, 0.0)
	g.status = "ready"
	print("=== source: %s ===" % ("PACK ÉDITEUR défaut" if use_editor else "CAMPAGNE PROCÉDURALE"))

	print("--- contenu du pack (niveau 0) ---")
	for gate in g.gates:
		print("  GATE z=%.0f hole(%.0f,%.0f) %0.fx%.0f opaque=%s kind=%s" % [gate["z"], gate.get("holeX",0), gate.get("holeY",0), gate.get("holeW",0), gate.get("holeH",0), str(gate.get("opaque")), str(gate.get("kind"))])
	for o in g.obstacles:
		print("  OBST z=%.0f (%.0f,%.0f) %.0fx%.0f kind=%s" % [o["z"], o["x"], o["y"], o["w"], o["h"], str(o.get("kind"))])

	var inp := InputState.new()
	var dt := 1.0 / 60.0
	var t := 0.0
	var lastZ := 0.0
	var stallT := 0.0
	var maxStall := 0.0
	var stallZ := 0.0
	while t < 45.0:
		DemoBot.human_speed = true
		DemoBot.avoid_obstacles = true
		DemoBot.PAD_HUMAN_SPEED = 2200.0
		DemoBot.demo_input(g, inp)
		inp.throttle = minf(inp.throttle, 1.0)
		inp.advanceFast = false
		g.step(dt, inp)
		t += dt
		if g.playerZ - lastZ < 0.5:
			stallT += dt
			if stallT > maxStall:
				maxStall = stallT
				stallZ = g.playerZ
		else:
			stallT = 0.0
		lastZ = g.playerZ
		if int(t * 2.0) != int((t - dt) * 2.0):   # ~toutes les 0.5s
			var nz := _next_gate_z(g)
			print("t=%.1f z=%.0f stage=%d %s lives=%d balls=%d stall=%.1f nextGate=%.0f" % [t, g.playerZ, g.stage(), g.status, g.lives, g.balls.size(), stallT, nz])
		if g.status == "win" or g.status == "gameover":
			print(">>> FIN status=%s à t=%.1f z=%.0f" % [g.status, t, g.playerZ])
			break
	print(">>> maxStall=%.1fs @z=%.0f · finalZ=%.0f · status=%s" % [maxStall, stallZ, g.playerZ, g.status])
	quit(0)

func _next_gate_z(g) -> float:
	var best := 1e9
	for gate in g.gates:
		if not gate.get("cleared") and float(gate["z"]) > g.playerZ and float(gate["z"]) < best:
			best = float(gate["z"])
	return best if best < 1e9 else -1.0
