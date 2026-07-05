## Debug one-shot: record and replay the demo cassette in lockstep until the first divergent state.
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const InputState := preload("res://core/input_state.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const OfficialLevels := preload("res://core/official_levels.gd")
const EditorLevel := preload("res://core/editor_level.gd")

func _arg_value(name: String, fallback: String) -> String:
	var prefix := name + "="
	for a in OS.get_cmdline_user_args():
		if String(a).begins_with(prefix):
			return String(a).substr(prefix.length())
	return fallback

func _make_game() -> Game:
	var g := Game.new()
	g.set_editor_pack(EditorLevel.normalize_pack(OfficialLevels.pack()))
	g.infiniteLives = false
	g.start_game(1, 0.0)
	return g

func _state(g: Game) -> Dictionary:
	var b = g.balls[0] if not g.balls.is_empty() else null
	return {
		"status": String(g.status),
		"stage": g.stage(),
		"z": snappedf(g.playerZ, 0.01),
		"lives": g.lives,
		"px": snappedf(g.paddle.x, 0.01),
		"py": snappedf(g.paddle.y, 0.01),
		"bx": snappedf(b.x, 0.01) if b != null else 99999.0,
		"by": snappedf(b.y, 0.01) if b != null else 99999.0,
		"bz": snappedf(b.z, 0.01) if b != null else 99999.0,
		"bvx": snappedf(b.vx, 0.01) if b != null else 99999.0,
		"bvy": snappedf(b.vy, 0.01) if b != null else 99999.0,
		"bvz": snappedf(b.vz, 0.01) if b != null else 99999.0,
		"stuck": bool(b.stuck) if b != null else false,
		"balls": g.balls.size(),
	}

func _copy_input(src: InputState, dst: InputState) -> void:
	dst.paddleX = src.paddleX
	dst.paddleY = src.paddleY
	dst.advance = src.advance
	dst.advanceFast = src.advanceFast
	dst.throttle = src.throttle
	dst.launch = src.launch
	dst.restart = src.restart
	dst.pauseToggle = src.pauseToggle
	dst.quit = src.quit
	dst.menuStart = src.menuStart

func _smooth_input(g: Game, raw: InputState, out: InputState, speed: float) -> void:
	var limX: float = maxf(1.0, g.world.HALF_W - g.paddle.eff_hw())
	var limY: float = maxf(1.0, g.world.HALF_H - g.paddle.eff_hh())
	var curX: float = clampf(g.paddle.x / limX, -1.0, 1.0)
	var curY: float = clampf(g.paddle.y / limY, -1.0, 1.0)
	var stepX: float = speed * C.FIXED_DT / limX
	var stepY: float = speed * C.FIXED_DT / limY
	_copy_input(raw, out)
	out.paddleX = move_toward(curX, raw.paddleX, stepX)
	out.paddleY = move_toward(curY, raw.paddleY, stepY)

func _initialize() -> void:
	var max_steps := int(_arg_value("--max-steps", "12000"))
	var pad_speed := float(_arg_value("--pad-speed", "3200"))
	var throttle_cap := float(_arg_value("--throttle", "0.78"))
	var rec := _make_game()
	var play := _make_game()
	var raw := InputState.new()
	var rec_inp := InputState.new()
	var play_inp := InputState.new()
	DemoBot.avoid_obstacles = true
	DemoBot.human_speed = false
	for step in range(max_steps):
		DemoBot.demo_input(rec, raw)
		raw.throttle = minf(raw.throttle, throttle_cap)
		raw.advanceFast = false
		var burst := step % 1320
		if (burst > 180 and burst < 330) or (burst > 780 and burst < 900):
			raw.advanceFast = true
			raw.throttle = C.FAST_FACTOR
		_smooth_input(rec, raw, rec_inp, pad_speed)
		_copy_input(rec_inp, play_inp)
		rec.step(C.FIXED_DT, rec_inp)
		play.step(C.FIXED_DT, play_inp)
		var a := _state(rec)
		var b := _state(play)
		if a != b:
			print("DIVERGE step=%d" % step)
			print("REC  ", a)
			print("PLAY ", b)
			quit(1)
			return
		if rec.stage() >= 4 or rec.status == "gameover":
			print("LOCKSTEP_OK step=%d state=%s" % [step, str(a)])
			quit(0)
			return
	print("LOCKSTEP_END state=%s" % str(_state(rec)))
	quit(0)
