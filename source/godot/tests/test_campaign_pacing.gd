## Test HEADLESS : récupération entre stages et tuning des pics des niveaux 7/9.
extends SceneTree

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const OfficialLevels := preload("res://core/official_levels.gd")

var _ok := true


func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  ✗ %s" % message)


func _initialize() -> void:
	_check(Game.campaign_stage_recovery(1) == 2, "stages 1-10 récupèrent 2 vies")
	_check(Game.campaign_stage_recovery(10) == 2, "stage 10 garde la récupération débutant")
	_check(Game.campaign_stage_recovery(11) == 1 and Game.campaign_stage_recovery(20) == 1, "stages 11-20 récupèrent 1 vie")
	_check(Game.campaign_stage_recovery(21) == 0, "plus de récupération automatique après 20")

	var game := Game.new()
	game.campaignRecovery = true
	game.lives = 1
	var early := game._apply_campaign_recovery(3)
	_check(game.lives == 3 and int(early["gain"]) == 2 and not bool(early["chapter"]), "validation early = +2")
	game.lives = 1
	var chapter := game._apply_campaign_recovery(4)
	_check(game.lives == C.START_LIVES and int(chapter["gain"]) == C.START_LIVES - 1 and bool(chapter["chapter"]), "fin de chapitre restaure le socle")
	game.lives = 7
	var bonus_safe := game._apply_campaign_recovery(8)
	_check(game.lives == 7 and int(bonus_safe["gain"]) == 0, "une vie bonus n'est jamais supprimée")
	game.campaignRecovery = false
	game.lives = 1
	var infinite := game._apply_campaign_recovery(4)
	_check(game.lives == 1 and int(infinite["gain"]) == 0, "Infini ne reçoit pas la récupération campagne")

	var pack := OfficialLevels.pack()
	_check(String(pack.get("tuning_revision", "")) == OfficialLevels.TUNING_REVISION, "révision tuning exposée")
	var levels: Array = pack.get("levels", [])
	var level_seven: Dictionary = levels[6]
	var safety_shields := 0
	for power in level_seven.get("powerups", []):
		if String(power.get("id", "")) == "l07_p_safety" and String(power.get("kind", "")) == "shield":
			safety_shields += 1
	_check(safety_shields == 1, "un seul bouclier de sécurité au niveau 7")
	var level_nine: Dictionary = levels[8]
	var last_gate: Dictionary = (level_nine.get("gates", []) as Array)[4]
	var last_hole: Dictionary = (last_gate.get("holes", []) as Array)[0]
	_check(float(last_hole.get("y", 999.0)) <= 235.0, "dernier trou L9 recentré")
	_check(float(last_hole.get("w", 0.0)) >= 400.0 and float(last_hole.get("h", 0.0)) >= 370.0, "dernier trou L9 élargi")

	if _ok:
		print("✅ CAMPAIGN PACING: recovery + tuning L7/L9")
	else:
		printerr("❌ CAMPAIGN PACING FAIL")
	quit(0 if _ok else 1)
