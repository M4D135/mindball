## QA outil: enregistre une piste d'inputs pour la démo OFFICIAL, puis peut la rejouer.
## Hors run-tests. Usage:
## Godot --headless --path . --script res://tests/qa_record_official_replay.gd -- --stages=8 --out=/tmp/ricochey_replay.json
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const InputState := preload("res://core/input_state.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const OfficialLevels := preload("res://core/official_levels.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const POS_Q := 1000000.0
const THR_Q := 1000000.0

func _arg_value(name: String, fallback: String) -> String:
	var prefix := name + "="
	for a in OS.get_cmdline_user_args():
		if String(a).begins_with(prefix):
			return String(a).substr(prefix.length())
	return fallback

func _arg_has(name: String) -> bool:
	return name in OS.get_cmdline_user_args()

func _make_game(world_w := -1.0, world_h := -1.0) -> Game:
	var g := Game.new()
	var ww := world_w if world_w > 0.0 else float(_arg_value("--world-w", str(C.HALF_W_PORTRAIT)))
	var wh := world_h if world_h > 0.0 else float(_arg_value("--world-h", str(C.HALF_H_PORTRAIT)))
	g.set_world_size(ww, wh)
	g.set_editor_pack(EditorLevel.normalize_pack(OfficialLevels.pack()))
	g.infiniteLives = not _arg_has("--finite")
	g.start_game(1, 0.0)
	return g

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
	out.advanceFast = raw.advanceFast

func _decode_sample_value(v, q: float, raw_limit: float) -> float:
	var f := float(v)
	return f if absf(f) <= raw_limit else f / q

func _record(world_w := -1.0, world_h := -1.0, pad_speed_override := -1.0) -> Dictionary:
	var target_stage := int(_arg_value("--stages", "8"))
	var sample_step := maxi(1, int(_arg_value("--sample-step", "4")))
	var pad_speed := pad_speed_override if pad_speed_override > 0.0 else float(_arg_value("--pad-speed", "1700"))
	var throttle_cap := float(_arg_value("--throttle", "0.72"))
	var max_steps := int(_arg_value("--max-steps", "420000"))
	var all_samples := _arg_has("--all-samples")
	var float_samples := _arg_has("--float-samples")
	var drive_stored := _arg_has("--drive-stored")
	var showcase := _arg_has("--showcase")
	var miss_stage := int(_arg_value("--miss-stage", "4"))
	var g := _make_game(world_w, world_h)
	var raw := InputState.new()
	var inp := InputState.new()
	var samples: Array = []
	var reached := 1
	var previous: Array = []
	var losses := 0
	var death_log: Array = []
	var forced_miss := false
	var missing := false
	var missing_since := -1
	var lives_before := g.lives
	var old_human := DemoBot.human_speed
	var old_avoid := DemoBot.avoid_obstacles
	DemoBot.human_speed = _arg_has("--human-speed")
	DemoBot.avoid_obstacles = true
	for step in range(max_steps):
		DemoBot.demo_input(g, raw)
		raw.throttle = minf(raw.throttle, throttle_cap)
		raw.advanceFast = false
		if showcase:
			var burst := step % 1320
			if (burst > 180 and burst < 330) or (burst > 780 and burst < 900):
				raw.advanceFast = true
				raw.throttle = C.FAST_FACTOR
			if not forced_miss and miss_stage > 0 and g.stage() >= miss_stage and not g.balls.is_empty():
				var b = g.balls[0]
				if (missing or (not b.stuck and b.vz < 0.0 and b.z - g.playerZ < 820.0)):
					missing = true
					if missing_since < 0:
						missing_since = step
					raw.advanceFast = false
					raw.throttle = 0.25
					raw.paddleX = -1.0 if b.x >= 0.0 else 1.0
					raw.paddleY = -1.0 if b.y >= 0.0 else 1.0
					if step - missing_since > 1400:
						forced_miss = true
						missing = false
		_smooth_input(g, raw, inp, pad_speed)
		if drive_stored:
			inp.paddleX = round(inp.paddleX * POS_Q) / POS_Q
			inp.paddleY = round(inp.paddleY * POS_Q) / POS_Q
			inp.throttle = round(inp.throttle * THR_Q) / THR_Q
		if step % sample_step == 0 or inp.launch:
			var q = [
				inp.paddleX if float_samples else int(round(inp.paddleX * POS_Q)),
				inp.paddleY if float_samples else int(round(inp.paddleY * POS_Q)),
				inp.throttle if float_samples else int(round(inp.throttle * THR_Q)),
				1 if inp.launch else 0,
				1 if inp.advanceFast else 0,
			]
			if all_samples or previous.is_empty() or q != previous:
				samples.append([step, q[0], q[1], q[2], q[3], q[4]])
				previous = q
		g.step(C.FIXED_DT, inp)
		for ev in g.events:
			if String(ev.get("type", "")) == "lose":
				losses += 1
				if death_log.size() < 12:
					death_log.append({"step": step, "stage": g.stage(), "z": g.playerZ, "x": g.paddle.x, "y": g.paddle.y})
		if showcase and not forced_miss and g.lives < lives_before:
			forced_miss = true
			missing = false
			missing_since = -1
			lives_before = g.lives
		reached = maxi(reached, g.stage())
		if g.stage() >= target_stage or g.status == "win":
			break
	DemoBot.human_speed = old_human
	DemoBot.avoid_obstacles = old_avoid
	return {
		"version": 1,
		"rate": 120,
		"world_w": g.world.HALF_W,
		"world_h": g.world.HALF_H,
		"sample_step": sample_step,
		"pad_speed": pad_speed,
		"throttle_cap": throttle_cap,
		"target_stage": target_stage,
		"miss_stage": miss_stage,
		"reached_stage": reached,
		"losses": losses,
		"death_log": death_log,
		"status": g.status,
		"steps": samples[-1][0] if samples.size() > 0 else 0,
		"samples": samples,
	}

func _sample_at(samples: Array, index: int, tick: int) -> Dictionary:
	if samples.is_empty():
		return {"index": 0, "x": 0.0, "y": 0.0, "thr": 0.0, "launch": false}
	var i := mini(index, samples.size() - 1)
	while i + 1 < samples.size() and int(samples[i + 1][0]) <= tick:
		i += 1
	var a: Array = samples[i]
	var x := _decode_sample_value(a[1], POS_Q, 2.0)
	var y := _decode_sample_value(a[2], POS_Q, 2.0)
	var thr := _decode_sample_value(a[3], THR_Q, 10.0)
	if i + 1 < samples.size():
		var b: Array = samples[i + 1]
		var t0 := int(a[0])
		var t1 := int(b[0])
		if tick > t0 and tick < t1:
			var k := float(tick - t0) / maxf(1.0, float(t1 - t0))
			x = lerpf(x, _decode_sample_value(b[1], POS_Q, 2.0), k)
			y = lerpf(y, _decode_sample_value(b[2], POS_Q, 2.0), k)
			thr = lerpf(thr, _decode_sample_value(b[3], THR_Q, 10.0), k)
	return {
		"index": i,
		"x": x,
		"y": y,
		"thr": thr,
		"launch": int(a[4]) != 0 and tick == int(a[0]),
		"fast": a.size() > 5 and int(a[5]) != 0,
	}

func _playback(data: Dictionary, world_w := -1.0, world_h := -1.0) -> Dictionary:
	var target_stage := int(data.get("target_stage", 8))
	var max_steps := int(_arg_value("--max-steps", "420000"))
	var ww := world_w if world_w > 0.0 else float(data.get("world_w", C.HALF_W_PORTRAIT))
	var wh := world_h if world_h > 0.0 else float(data.get("world_h", C.HALF_H_PORTRAIT))
	var g := _make_game(ww, wh)
	var inp := InputState.new()
	var samples: Array = data.get("samples", [])
	var idx := 0
	var reached := 1
	var losses := 0
	for tick in range(max_steps):
		var s := _sample_at(samples, idx, tick)
		idx = int(s["index"])
		inp.paddleX = float(s["x"])
		inp.paddleY = float(s["y"])
		inp.throttle = float(s["thr"])
		inp.advance = inp.throttle > 0.0
		inp.advanceFast = bool(s.get("fast", false)) and inp.advance
		if inp.advanceFast and inp.throttle < C.FAST_FACTOR:
			inp.throttle = C.FAST_FACTOR
		inp.launch = bool(s["launch"])
		g.step(C.FIXED_DT, inp)
		for ev in g.events:
			if String(ev.get("type", "")) == "lose":
				losses += 1
		reached = maxi(reached, g.stage())
		if g.stage() >= target_stage or g.status == "win":
			break
	return {"reached_stage": reached, "status": g.status, "tick": int(data.get("steps", 0)), "losses": losses}

func _write_data(data: Dictionary, out: String, gd_out: String) -> void:
	if out != "":
		var f := FileAccess.open(out, FileAccess.WRITE)
		if f != null:
			f.store_string(JSON.stringify(data))
	if gd_out != "":
		var fg := FileAccess.open(gd_out, FileAccess.WRITE)
		if fg != null:
			fg.store_string("## DemoReplayData.gd -- generated input cassette for attract/demo mode.\n")
			fg.store_string("class_name DemoReplayData\nextends RefCounted\n\n")
			fg.store_string("const DATA_JSON := \"\"\"")
			fg.store_string(JSON.stringify(data))
			fg.store_string("\"\"\"\n\n")
			fg.store_string("static func data() -> Dictionary:\n")
			fg.store_string("\tvar parsed = JSON.parse_string(DATA_JSON)\n")
			fg.store_string("\treturn parsed if typeof(parsed) == TYPE_DICTIONARY else {}\n")

func _parse_world_widths() -> Array:
	var raw := _arg_value("--world-widths", "")
	var out: Array = []
	if raw == "":
		return out
	for part in raw.split(",", false):
		var w := String(part).strip_edges().to_float()
		if w > 0.0 and not out.has(w):
			out.append(w)
	return out

func _pad_speed_for_width(width: float, fallback: float) -> float:
	var raw := _arg_value("--pad-speeds", "")
	for part in raw.split(",", false):
		var pair := String(part).split(":", false, 1)
		if pair.size() == 2 and absf(String(pair[0]).to_float() - width) < 0.5:
			return maxf(100.0, String(pair[1]).to_float())
	return fallback

func _initialize() -> void:
	var out := _arg_value("--out", "")
	if out != "":
		pass
	var gd_out := _arg_value("--gd-out", "")
	var widths := _parse_world_widths()
	if not widths.is_empty():
		var tracks: Array = []
		var ok := true
		for w in widths:
			var default_pad_speed := float(_arg_value("--pad-speed", "1700"))
			var data := _record(float(w), float(_arg_value("--world-h", str(C.HALF_H_PORTRAIT))), _pad_speed_for_width(float(w), default_pad_speed))
			var pb := _playback(data, float(w), float(data.get("world_h", C.HALF_H_PORTRAIT)))
			tracks.append(data)
			print("REC width=%.1f reached=%d losses=%d samples=%d steps=%d status=%s" % [float(w), data["reached_stage"], data["losses"], data["samples"].size(), data["steps"], data["status"]])
			if int(data["losses"]) > 0:
				print("  deaths=", JSON.stringify(data.get("death_log", [])))
			print("PLAY width=%.1f reached=%d losses=%d status=%s" % [float(w), pb["reached_stage"], pb["losses"], pb["status"]])
			var target := int(data["target_stage"])
			var won := String(pb["status"]) == "win"
			if (not won and int(pb["reached_stage"]) < target) or int(pb["losses"]) > 0 or int(data["losses"]) > 0:
				ok = false
				printerr("REPLAY_FAIL width=%.1f target=%d reached=%d losses=%d status=%s" % [float(w), target, pb["reached_stage"], pb["losses"], pb["status"]])
		var matrix := {
			"version": 2,
			"rate": 120,
			"target_stage": int(_arg_value("--stages", "8")),
			"tracks": tracks,
		}
		_write_data(matrix, out, gd_out)
		if ok:
			print("REPLAY_MATRIX_OK tracks=%d" % tracks.size())
			quit(0)
			return
		quit(1)
		return
	var data := _record()
	var pb := _playback(data)
	_write_data(data, out, gd_out)
	print("REC reached=%d losses=%d samples=%d steps=%d status=%s" % [data["reached_stage"], data["losses"], data["samples"].size(), data["steps"], data["status"]])
	if int(data["losses"]) > 0:
		print("  deaths=", JSON.stringify(data.get("death_log", [])))
	print("PLAY reached=%d losses=%d status=%s" % [pb["reached_stage"], pb["losses"], pb["status"]])
	var target := int(data["target_stage"])
	var won := String(pb["status"]) == "win"
	if (not won and int(pb["reached_stage"]) < target) or int(pb["losses"]) > 0 or int(data["losses"]) > 0:
		printerr("REPLAY_FAIL target=%d reached=%d losses=%d status=%s" % [target, pb["reached_stage"], pb["losses"], pb["status"]])
		quit(1)
	else:
		print("REPLAY_OK target=%d" % target)
		quit(0)
