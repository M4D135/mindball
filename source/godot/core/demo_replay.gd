## DemoReplay -- lecteur de "cassette" d'inputs pour le mode démo.
## Le jeu ne décide plus en live comme un bot : il rejoue une prise Épisode 1 enregistrée.
class_name DemoReplay
extends RefCounted

const C := preload("res://core/constants.gd")
const DemoReplayData := preload("res://core/demo_replay_data.gd")
const POS_Q := 1000000.0
const THR_Q := 1000000.0

var _loaded := false
var _tracks: Array = []
var _samples: Array = []
var _idx := 0
var _tick := 0
var _target_stage := 12
var _selected := false

func _ensure_loaded() -> bool:
	if _loaded:
		return not _tracks.is_empty()
	_loaded = true
	var data := DemoReplayData.data()
	_tracks = []
	var raw_tracks = data.get("tracks", [])
	var raw_samples = data.get("samples", [])
	if typeof(raw_tracks) == TYPE_ARRAY and not raw_tracks.is_empty():
		for t in raw_tracks:
			if typeof(t) == TYPE_DICTIONARY and typeof(t.get("samples", [])) == TYPE_ARRAY and not t["samples"].is_empty():
				_tracks.append(t)
	elif typeof(raw_samples) == TYPE_ARRAY and not raw_samples.is_empty():
		_tracks.append(data)
	reset()
	return not _tracks.is_empty()

func reset() -> void:
	_idx = 0
	_tick = 0
	_selected = false
	_samples = []

func _select_track(g) -> bool:
	if not _ensure_loaded():
		return false
	if _selected and not _samples.is_empty():
		return true
	var want_w := float(C.HALF_W_PORTRAIT)
	if g != null and g.get("world") != null:
		want_w = float(g.world.HALF_W)
	var best: Dictionary = _tracks[0]
	var best_d := absf(float(best.get("world_w", C.HALF_W_PORTRAIT)) - want_w)
	for t in _tracks:
		var d := absf(float(t.get("world_w", C.HALF_W_PORTRAIT)) - want_w)
		if d < best_d:
			best = t
			best_d = d
	_samples = best.get("samples", []) if typeof(best.get("samples", [])) == TYPE_ARRAY else []
	_target_stage = int(best.get("target_stage", 12))
	_idx = 0
	_tick = 0
	_selected = true
	return not _samples.is_empty()

func target_stage(g = null) -> int:
	_select_track(g)
	return _target_stage

func finished(g) -> bool:
	if not _select_track(g):
		return true
	if String(g.status) == "win":
		return true
	if g.stage() >= _target_stage:
		return true
	var last: Array = _samples[_samples.size() - 1]
	return _tick > int(last[0]) + 240

func fill_input(g, inp, dt: float) -> bool:
	if finished(g):
		return false
	var tick0 := _tick
	var step := 1
	if dt > 0.0:
		step = maxi(1, int(round(dt / C.FIXED_DT)))
	var tick1 := tick0 + step
	var s := _sample_at(_tick)
	inp.paddleX = float(s["x"])
	inp.paddleY = float(s["y"])
	inp.throttle = float(s["thr"])
	inp.advance = inp.throttle > 0.0
	inp.advanceFast = bool(s.get("fast", false)) and inp.advance
	if inp.advanceFast and inp.throttle < C.FAST_FACTOR:
		inp.throttle = C.FAST_FACTOR
	var launch_now := bool(s["launch"])
	var scan := _idx
	while scan < _samples.size():
		var st := int((_samples[scan] as Array)[0])
		if st >= tick1:
			break
		if st >= tick0 and int((_samples[scan] as Array)[4]) != 0:
			launch_now = true
			break
		scan += 1
	inp.launch = launch_now
	inp.restart = false
	inp.pauseToggle = false
	inp.quit = false
	inp.menuStart = 0
	_tick = tick1
	return true

func _decode(v, q: float, raw_limit: float) -> float:
	var f := float(v)
	return f if absf(f) <= raw_limit else f / q

func _sample_at(tick: int) -> Dictionary:
	while _idx + 1 < _samples.size() and int(_samples[_idx + 1][0]) <= tick:
		_idx += 1
	var a: Array = _samples[_idx]
	var x := _decode(a[1], POS_Q, 2.0)
	var y := _decode(a[2], POS_Q, 2.0)
	var thr := _decode(a[3], THR_Q, 10.0)
	if _idx + 1 < _samples.size():
		var b: Array = _samples[_idx + 1]
		var t0 := int(a[0])
		var t1 := int(b[0])
		if tick > t0 and tick < t1:
			var k := float(tick - t0) / maxf(1.0, float(t1 - t0))
			x = lerpf(x, _decode(b[1], POS_Q, 2.0), k)
			y = lerpf(y, _decode(b[2], POS_Q, 2.0), k)
			thr = lerpf(thr, _decode(b[3], THR_Q, 10.0), k)
	return {
		"x": x,
		"y": y,
		"thr": thr,
		"launch": int(a[4]) != 0 and tick == int(a[0]),
		"fast": a.size() > 5 and int(a[5]) != 0,
	}
