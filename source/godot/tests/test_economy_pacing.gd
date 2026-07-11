## Contrat de pacing : les prix et la formule de récompense doivent rester cohérents.
## Le banc réaliste détaillé vit dans qa_cosmetic_economy.gd ; ce test pur verrouille
## les bornes produit sans rejouer cinq simulations longues à chaque run-tests.
extends SceneTree

const Progression := preload("res://core/progression.gd")
const Cosmetics := preload("res://core/cosmetics.gd")

var _ok := true


func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  ✗ " + message)


func _apply_demo_run(profile: Dictionary, score: int) -> Dictionary:
	return Progression.apply_run(profile, {
		"score": score,
		"stageReached": 5,
		"rewardStage": 5,
		"wallsBroken": 0,
	})


func _test_representative_five_runs() -> void:
	var profile := Progression.default_profile()
	var first_style_run := 0
	var first_ball_run := 0
	for run_number in range(1, 6):
		var reward := _apply_demo_run(profile, 110000)
		_check(int(reward.get("shards", 0)) == 50, "run %d plafonné à 50 éclats" % run_number)
		_check(int(reward.get("xp", 0)) == 600, "run %d plafonné à 600 XP" % run_number)
		if first_style_run == 0 and int(profile.get("shards", 0)) >= 150:
			first_style_run = run_number
		if first_ball_run == 0 and int(profile.get("shards", 0)) >= 200:
			first_ball_run = run_number
	_check(first_style_run == 3, "premier style au troisième run modélisé")
	_check(first_ball_run == 4, "première bille au quatrième run modélisé")
	_check(int(profile.get("shards", 0)) == 250, "cinq runs = 250 éclats avant dépense")
	_check(int(Progression.level_info(float(profile.get("xp", 0))).get("level", 1)) == 5, "cinq runs plafonnés = niveau 5")


func _test_purchase_route_and_low_score_floor() -> void:
	var buyer := Progression.default_profile()
	for _run_number in range(3):
		_apply_demo_run(buyer, 110000)
	_check(Progression.buy_or_equip(buyer, Cosmetics.KIND_PADDLE, 1), "Cyan achetable au troisième run")
	_check(int(buyer.get("shards", -1)) == 0, "achat Cyan consomme exactement le premier palier")
	for _run_number in range(2):
		_apply_demo_run(buyer, 110000)
	var next := Cosmetics.next_goal(buyer)
	_check(String(next.get("name", "")) == "Or" and int(next.get("price", 0)) == 200, "Or devient l'objectif suivant")
	_check(int(buyer.get("shards", 0)) == 100 and not bool(next.get("affordable", true)), "deux runs après Cyan ne donnent pas déjà Or")

	var low_score := Progression.default_profile()
	for _run_number in range(5):
		var reward := _apply_demo_run(low_score, 0)
		_check(int(reward.get("shards", 0)) == 30, "run sans score garde 30 éclats de progression")
	_check(int(low_score.get("shards", 0)) == 150, "cinq clears sans score atteignent encore le premier style")


func _test_anti_farm_caps() -> void:
	var one_stage := Progression.run_rewards(Progression.MAX_SCALAR, 1)
	_check(int(one_stage.get("shards", 0)) == 10, "un stage ne peut produire que 10 éclats")
	_check(int(one_stage.get("xp", 0)) == 120, "un stage ne peut produire que 120 XP")
	var continued_segment := Progression.run_rewards(Progression.MAX_SCALAR, 2)
	_check(int(continued_segment.get("shards", 0)) == 20, "continue de deux stages plafonné à 20 éclats")
	_check(int(continued_segment.get("xp", 0)) == 240, "continue de deux stages plafonné à 240 XP")


func _initialize() -> void:
	_test_representative_five_runs()
	_test_purchase_route_and_low_score_floor()
	_test_anti_farm_caps()
	print("✅ ECONOMIE: cinq runs + caps anti-farm + route cosmétique" if _ok else "❌ ECONOMIE")
	quit(0 if _ok else 1)
