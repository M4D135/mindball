## Profilage RENDU natif hors run-tests : charge la vraie scène 3D, joue une démo riche,
## chauffe le renderer puis publie un JSON comparable avant/après optimisation.
##
## Exemple :
## Godot --path . --windowed --resolution 1280x720 --script res://tests/qa_render_profile.gd \
##   -- --windowed --quality-strong --perf-seconds=8 --perf-stage=8
extends SceneTree

const C := preload("res://core/constants.gd")
const PerformanceBudget := preload("res://platform/performance_budget.gd")

const DEFAULT_WARMUP_MS := 3000
const DEFAULT_SAMPLE_MS := 8000

var _scene
var _warmup_ms := DEFAULT_WARMUP_MS
var _sample_ms := DEFAULT_SAMPLE_MS
var _stage := 8
var _booted := false
var _started_ms := 0
var _sampling_ms := 0
var _samples_dt_ms: Array[float] = []
var _samples_process_ms: Array[float] = []
var _samples_draw_calls: Array[float] = []
var _samples_primitives: Array[float] = []
var _peak_static_bytes := 0.0
var _peak_video_bytes := 0.0
var _peak_resources := 0.0
var _peak_nodes := 0.0

func _arg_int(prefix: String, fallback: int) -> int:
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with(prefix):
			return maxi(1, arg.substr(prefix.length()).to_int())
	return fallback

func _initialize() -> void:
	_warmup_ms = _arg_int("--perf-warmup-ms=", DEFAULT_WARMUP_MS)
	_sample_ms = _arg_int("--perf-seconds=", DEFAULT_SAMPLE_MS / 1000) * 1000
	_stage = _arg_int("--perf-stage=", 8)
	_scene = load("res://main3d.tscn").instantiate()
	get_root().add_child(_scene)

func _mean(values: Array[float]) -> float:
	if values.is_empty():
		return 0.0
	var total := 0.0
	for value in values:
		total += value
	return total / float(values.size())

func _percentile(values: Array[float], ratio: float) -> float:
	if values.is_empty():
		return 0.0
	var ordered := values.duplicate()
	ordered.sort()
	var index := clampi(int(ceil(ratio * float(ordered.size()))) - 1, 0, ordered.size() - 1)
	return ordered[index]

func _mb(bytes: float) -> float:
	return snappedf(bytes / (1024.0 * 1024.0), 0.01)

func _sample(dt: float) -> void:
	_samples_dt_ms.append(dt * 1000.0)
	_samples_process_ms.append(Performance.get_monitor(Performance.TIME_PROCESS) * 1000.0)
	_samples_draw_calls.append(Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME))
	_samples_primitives.append(Performance.get_monitor(Performance.RENDER_TOTAL_PRIMITIVES_IN_FRAME))
	_peak_static_bytes = maxf(_peak_static_bytes, Performance.get_monitor(Performance.MEMORY_STATIC))
	_peak_video_bytes = maxf(_peak_video_bytes, Performance.get_monitor(Performance.RENDER_VIDEO_MEM_USED))
	_peak_resources = maxf(_peak_resources, Performance.get_monitor(Performance.OBJECT_RESOURCE_COUNT))
	_peak_nodes = maxf(_peak_nodes, Performance.get_monitor(Performance.OBJECT_NODE_COUNT))

func _finish() -> void:
	var avg_dt := _mean(_samples_dt_ms)
	var frame_p99 := snappedf(_percentile(_samples_dt_ms, 0.99), 0.01)
	var result := {
		"quality": int(_scene._renderQuality),
		"stage": _stage,
		"viewport": [get_root().size.x, get_root().size.y],
		"samples": _samples_dt_ms.size(),
		"fps_mean": snappedf(1000.0 / avg_dt, 0.1) if avg_dt > 0.0 else 0.0,
		"frame_ms_mean": snappedf(avg_dt, 0.01),
		"frame_ms_p95": snappedf(_percentile(_samples_dt_ms, 0.95), 0.01),
		"frame_ms_p99": frame_p99,
		"process_ms_mean": snappedf(_mean(_samples_process_ms), 0.01),
		"process_ms_p95": snappedf(_percentile(_samples_process_ms, 0.95), 0.01),
		"draw_calls_mean": roundi(_mean(_samples_draw_calls)),
		"primitives_mean": roundi(_mean(_samples_primitives)),
		"static_mem_mb_peak": _mb(_peak_static_bytes),
		"video_mem_mb_peak": _mb(_peak_video_bytes),
		"resources_peak": roundi(_peak_resources),
		"nodes_peak": roundi(_peak_nodes),
	}
	result["budget"] = PerformanceBudget.evaluate(result)
	print("PERF_JSON " + JSON.stringify(result))
	_scene.free()
	_scene = null
	quit()

func _process(dt: float) -> bool:
	if not _booted:
		if _scene == null or _scene.game == null:
			return false
		_scene._begin_demo_session(false, float(_stage - 1) * C.STAGE_SPAN)
		_started_ms = Time.get_ticks_msec()
		_booted = true
		print("PERF_WARMUP stage=%d quality=%d warmup_ms=%d sample_ms=%d" % [_stage, int(_scene._renderQuality), _warmup_ms, _sample_ms])
		return false
	var now := Time.get_ticks_msec()
	if now - _started_ms < _warmup_ms:
		return false
	if _sampling_ms == 0:
		_sampling_ms = now
	_sample(dt)
	if now - _sampling_ms >= _sample_ms:
		_finish()
	return false
