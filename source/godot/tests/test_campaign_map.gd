## Test HEADLESS : carte de campagne, déverrouillage et agrégation des médailles.
## Lancer : Godot --headless --path . --script res://tests/test_campaign_map.gd
extends SceneTree

const CampaignMap := preload("res://core/campaign_map.gd")
const PerformanceMedals := preload("res://core/performance_medals.gd")

var _ok := true


func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  ✗ %s" % message)


func _initialize() -> void:
	_check(CampaignMap.chapter_count(50) == 13, "50 stages = 13 chapitres")
	_check(CampaignMap.chapter_for_stage(50, 50) == 13, "stage 50 dans chapitre 13")
	_check(CampaignMap.current_chapter(0, 50) == 1, "profil neuf au chapitre 1")
	_check(CampaignMap.current_chapter(4, 50) == 2, "stage 4 fini ouvre chapitre 2")

	var profile := {
		"bestStage": 4,
		"bestCompletedStage": 4,
		"stageMedals": {
			"generated:1": PerformanceMedals.pack(3, 2, 1),
			"generated:2": PerformanceMedals.pack(3, 3, 3),
			"official:1": PerformanceMedals.pack(1, 1, 1),
		},
	}
	var model := CampaignMap.build(profile, "generated", 50)
	var chapters: Array = model["chapters"]
	var first: Dictionary = chapters[0]
	var second: Dictionary = chapters[1]
	var last: Dictionary = chapters[12]
	_check(int(model["current"]) == 2, "modèle sélectionne le prochain chapitre")
	_check(bool(first["completed"]), "chapitre 1 terminé")
	_check(bool(second["unlocked"]) and not bool(second["completed"]), "chapitre 2 ouvert")
	_check(int(second["recommended_stage"]) == 5, "reprise conseillée au stage 5")
	_check(not bool(chapters[2]["unlocked"]), "chapitre 3 verrouillé")
	_check(int(first["points"]) == 15, "médailles du bon mode agrégées")
	_check(int(last["first_stage"]) == 49 and int(last["last_stage"]) == 50, "dernier chapitre tronqué")
	_check(int(last["max_points"]) == 18, "maximum du dernier chapitre = 18")
	_check(int(model["max_points"]) == 450, "maximum campagne = 450")
	var failed_stage_five := CampaignMap.build({"bestStage": 5, "bestCompletedStage": 4}, "generated", 50)
	var failed_chapter_two: Dictionary = (failed_stage_five["chapters"] as Array)[1]
	var failed_stages: Array = failed_chapter_two["stages"]
	_check(int(failed_chapter_two["recommended_stage"]) == 5, "mourir au stage 5 conseille encore le stage 5")
	_check(bool(failed_stages[0]["unlocked"]) and not bool(failed_stages[1]["unlocked"]), "mourir au stage 5 n'ouvre pas le stage 6")

	var empty := CampaignMap.build({}, "infinite", 0)
	_check(int(empty["count"]) == 0 and (empty["chapters"] as Array).is_empty(), "mode sans fin sans faux chapitre")

	if _ok:
		print("✅ CAMPAIGN MAP: 13 chapitres + verrous + médailles")
	else:
		printerr("❌ CAMPAIGN MAP FAIL")
	quit(0 if _ok else 1)
