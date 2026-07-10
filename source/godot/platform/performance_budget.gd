## Budget vérifiable du profilage de rendu. Les seuils ciblent le scénario stage 8,
## sans prétendre remplacer une validation sur appareil physique.
class_name RicocheyPerformanceBudget
extends RefCounted

const PerformanceProfile := preload("res://platform/performance_profile.gd")

const FRAME_P99_LIMIT_MS := 20.0
const DRAW_CALLS_LIMIT := 70
const WEAK_PRIMITIVES_LIMIT := 6000
const WEAK_VIDEO_MEM_LIMIT_MB := 200.0

static func evaluate(sample: Dictionary) -> Dictionary:
	var failures: Array[String] = []
	var frame_p99 := float(sample.get("frame_ms_p99", INF))
	var draw_calls := int(sample.get("draw_calls_mean", 999999))
	var quality := int(sample.get("quality", -1))
	if not is_finite(frame_p99) or frame_p99 > FRAME_P99_LIMIT_MS:
		failures.append("frame_p99")
	if draw_calls > DRAW_CALLS_LIMIT:
		failures.append("draw_calls")
	if quality == PerformanceProfile.WEAK:
		if int(sample.get("primitives_mean", 999999)) > WEAK_PRIMITIVES_LIMIT:
			failures.append("weak_primitives")
		if float(sample.get("video_mem_mb_peak", INF)) > WEAK_VIDEO_MEM_LIMIT_MB:
			failures.append("weak_video_memory")
	return {
		"pass": failures.is_empty(),
		"failures": failures,
	}
