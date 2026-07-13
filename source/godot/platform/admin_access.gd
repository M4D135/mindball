## Garde d'accès aux outils de développement Ricochey.
## Le code seul n'est jamais une frontière de sécurité : le runtime doit aussi
## être un build debug natif ou une page Web explicitement ouverte sur localhost.
class_name RicocheyAdminAccess
extends RefCounted

const Progression := preload("res://core/progression.gd")

const CODE_HASH := "9ab4572156bc032ee44cf6bc84377eb3357c028582eb009c8bfc56b59138f1aa"


static func normalize_code(value: String) -> String:
	return value.strip_edges().to_upper()


static func validate_code(value: String) -> bool:
	return normalize_code(value).sha256_text() == CODE_HASH


static func runtime_allowed(debug_build: bool, web_runtime: bool, local_web_request: bool, admin_feature := false) -> bool:
	if web_runtime:
		return local_web_request and admin_feature
	return debug_build


## Copie de travail strictement volatile : aucun droit admin ne doit modifier le
## profil joueur persistant, même si la session se termine brutalement.
static func session_profile(source: Dictionary, stage_count := 50) -> Dictionary:
	var out := Progression.normalize_profile(source).duplicate(true)
	var last_stage := maxi(1, stage_count)
	out["bestStage"] = maxi(int(out.get("bestStage", 0)), last_stage)
	out["bestCompletedStage"] = maxi(int(out.get("bestCompletedStage", 0)), last_stage)
	var all_ball: Array = []
	for index in range(Progression.BALL_SKINS.size()):
		all_ball.append(index)
	var all_paddle: Array = []
	for index in range(Progression.PADDLE_SKINS.size()):
		all_paddle.append(index)
	out["ownedBall"] = all_ball
	out["ownedPaddle"] = all_paddle
	var all_achievements: Array = []
	for raw in Progression.ACHIEVEMENT_DEFS:
		if raw is Dictionary:
			all_achievements.append(String((raw as Dictionary).get("id", "")))
	out["achievements"] = all_achievements
	return out
