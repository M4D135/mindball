## CampaignMap — modèle pur de la carte de campagne.
## Un chapitre contient quatre stages ; le dernier peut en contenir moins.
## La carte ne crée aucun verrou artificiel : le prochain stage après la dernière validation
## est accessible, tous les stages précédents sont rejouables.
class_name CampaignMap
extends RefCounted

const PerformanceMedals := preload("res://core/performance_medals.gd")

const STAGES_PER_CHAPTER := 4


static func chapter_count(total_stages: int) -> int:
	var total := clampi(total_stages, 0, PerformanceMedals.MAX_STAGE)
	return ceili(float(total) / float(STAGES_PER_CHAPTER)) if total > 0 else 0


static func chapter_for_stage(stage: int, total_stages: int) -> int:
	var count := chapter_count(total_stages)
	if count <= 0:
		return 0
	var safe_stage := clampi(stage, 1, total_stages)
	return clampi(int(floor(float(safe_stage - 1) / float(STAGES_PER_CHAPTER))) + 1, 1, count)


static func current_chapter(completed_stage: int, total_stages: int) -> int:
	var total := clampi(total_stages, 0, PerformanceMedals.MAX_STAGE)
	if total <= 0:
		return 0
	# Le chapitre courant contient le prochain stage jouable. Quand la campagne
	# est terminée, on garde le dernier chapitre sélectionné.
	var next_stage := clampi(maxi(1, completed_stage + 1), 1, total)
	return chapter_for_stage(next_stage, total)


static func _safe_mode(mode: String) -> String:
	return mode if mode in PerformanceMedals.MODES else "generated"


static func build(profile: Dictionary, mode: String, total_stages: int) -> Dictionary:
	var total := clampi(total_stages, 0, PerformanceMedals.MAX_STAGE)
	var safe_mode := _safe_mode(mode)
	var count := chapter_count(total)
	if count <= 0:
		return {
			"mode": safe_mode,
			"total_stages": 0,
			"count": 0,
			"current": 0,
			"best_stage": 0,
			"best_completed_stage": 0,
			"total_points": 0,
			"max_points": 0,
			"chapters": [],
		}

	# `bestStage` est historiquement le stage ATTEINT, même si la bille y meurt.
	# Un vieux profil sans champ dédié a donc terminé au minimum bestStage-1.
	var legacy_completed := maxi(0, int(profile.get("bestStage", 0)) - 1)
	var completed_stage := clampi(int(profile.get("bestCompletedStage", legacy_completed)), 0, total)
	var current := current_chapter(completed_stage, total)
	var unlocked_through := mini(total, maxi(1, completed_stage + 1))
	var records: Dictionary = profile.get("stageMedals", {}) if profile.get("stageMedals", {}) is Dictionary else {}
	var chapters: Array[Dictionary] = []
	var all_points := 0

	for chapter in range(1, count + 1):
		var first_stage := (chapter - 1) * STAGES_PER_CHAPTER + 1
		var last_stage := mini(total, first_stage + STAGES_PER_CHAPTER - 1)
		var stages: Array[Dictionary] = []
		var points := 0
		for stage in range(first_stage, last_stage + 1):
			var code := clampi(int(records.get(PerformanceMedals.record_key(safe_mode, stage), 0)), 0, 63)
			var stage_points := PerformanceMedals.points(code)
			points += stage_points
			stages.append({
				"stage": stage,
				"code": code,
				"points": stage_points,
				"unlocked": stage <= unlocked_through,
				"completed": stage <= completed_stage,
			})
		all_points += points
		var completed := completed_stage >= last_stage
		var recommended := first_stage
		if chapter == current and not completed:
			recommended = clampi(completed_stage + 1, first_stage, last_stage)
		chapters.append({
			"chapter": chapter,
			"first_stage": first_stage,
			"last_stage": last_stage,
			"points": points,
			"max_points": stages.size() * 9,
			"unlocked": first_stage <= unlocked_through,
			"completed": completed,
			"current": chapter == current,
			"recommended_stage": recommended,
			"stages": stages,
		})

	return {
		"mode": safe_mode,
		"total_stages": total,
		"count": count,
		"current": current,
		"best_stage": clampi(int(profile.get("bestStage", completed_stage)), completed_stage, total),
		"best_completed_stage": completed_stage,
		"total_points": all_points,
		"max_points": total * 9,
		"chapters": chapters,
	}
