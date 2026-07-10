extends SceneTree

const Daily := preload("res://platform/daily_challenge.gd")

const TEST_PATH := "user://test_ricochey_daily.json"

var _ok := true

func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  FAIL " + message)

func _initialize() -> void:
	Daily.clear_state(TEST_PATH)
	_test_dates_and_seed()
	_test_pack_selection()
	_test_state_and_streak()
	_test_corruption_recovery()
	_test_runtime_contract()
	Daily.clear_state(TEST_PATH)
	if _ok:
		print("✅ DAILY: seed UTC + cinq paliers + best + serie idempotente")
	else:
		printerr("❌ DAILY")
	quit(0 if _ok else 1)

func _test_dates_and_seed() -> void:
	_check(Daily.normalize_id("2028-02-29") == "2028-02-29", "annee bissextile acceptee")
	_check(Daily.normalize_id("2027-02-29") == "", "date impossible refusee")
	_check(Daily.normalize_id("2026-7-10") == "", "format canonique exige")
	_check(Daily.day_index("1970-01-01") == -1, "dates pre-projet refusees")
	_check(Daily.day_index("2026-07-11") == Daily.day_index("2026-07-10") + 1, "jours UTC consecutifs")
	var seed := Daily.seed_for("2026-07-10")
	_check(seed != 0 and seed == Daily.seed_for("2026-07-10"), "seed stable")
	_check(seed != Daily.seed_for("2026-07-11"), "seed change chaque jour")
	_check(Daily.submission_context("2026-07-11") == Daily.submission_context("2026-07-10") + Daily.CONTEXT_RULESET_BASE, "contexte classement encode le jour")
	_check(Daily.submission_context("invalide") == -1, "contexte invalide refuse")

func _test_pack_selection() -> void:
	var levels: Array = []
	for index in range(50):
		levels.append({"name": "L%d" % (index + 1), "index": index})
	var source := {"title": "IA", "levels": levels, "library": [], "recent_colors": ["fff"]}
	var indexes := Daily.selected_indexes(50, "2026-07-10")
	_check(indexes.size() == Daily.STAGE_COUNT, "cinq index selectionnes")
	_check(Daily.selected_indexes(50, "date-invalide").is_empty(), "date invalide ne produit aucun pack")
	var unique := {}
	for slot in range(indexes.size()):
		var index := indexes[slot]
		unique[index] = true
		_check(index >= slot * 10 and index < (slot + 1) * 10, "niveau %d dans son palier" % (slot + 1))
	_check(unique.size() == Daily.STAGE_COUNT, "niveaux uniques")
	_check(indexes == Daily.selected_indexes(50, "2026-07-10"), "selection reproductible")
	var pack := Daily.build_pack(source, "2026-07-10")
	_check((pack["levels"] as Array).size() == Daily.STAGE_COUNT, "pack quotidien cinq niveaux")
	(pack["levels"] as Array)[0]["name"] = "modifie"
	_check(String(levels[indexes[0]]["name"]) != "modifie", "pack source non mute")

func _test_state_and_streak() -> void:
	var first := Daily.record_result("run-1", "2026-07-10", 1200, 3, false, TEST_PATH)
	_check(bool(first.get("ok", false)), "premier resultat sauve")
	_check(bool(first.get("improved", false)), "premier score positif devient un best")
	_check(int(first["attempts"]) == 1 and int(first["streak"]) == 1, "premiere participation ouvre serie")
	_check(int(first["best_score"]) == 1200 and int(first["best_stage"]) == 3, "premier best conserve")
	var duplicate := Daily.record_result("run-1", "2026-07-10", 9999, 5, true, TEST_PATH)
	_check(bool(duplicate.get("duplicate", false)), "run idempotente detectee")
	_check(not bool(duplicate.get("improved", true)), "doublon ne republie jamais le score")
	_check(int(duplicate["attempts"]) == 1 and int(duplicate["best_score"]) == 1200, "doublon ne recompte rien")
	var retry := Daily.record_result("run-2", "2026-07-10", 1800, 5, true, TEST_PATH)
	_check(int(retry["attempts"]) == 2 and int(retry["best_score"]) == 1800, "retry ameliore best")
	_check(bool(retry.get("improved", false)), "nouveau record signale")
	var lower := Daily.record_result("run-2b", "2026-07-10", 1500, 5, true, TEST_PATH)
	_check(not bool(lower.get("improved", true)) and int(lower["best_score"]) == 1800, "score inferieur non republie")
	_check(bool(retry["cleared"]) and int(retry["streak"]) == 1, "clear memorise sans gonfler serie")
	var next := Daily.record_result("run-3", "2026-07-11", 900, 2, false, TEST_PATH)
	_check(int(next["streak"]) == 2 and int(next["best_streak"]) == 2, "jour consecutif prolonge serie")
	_check(int(next["attempts"]) == 1 and int(next["best_score"]) == 900 and bool(next.get("improved", false)), "best quotidien reinitialise")
	var missed := Daily.record_result("run-4", "2026-07-13", 700, 2, false, TEST_PATH)
	_check(int(missed["streak"]) == 1 and int(missed["best_streak"]) == 2, "jour manque remet serie active a un")
	var tomorrow_view := Daily.view_for(Daily.load_state(TEST_PATH), "2026-07-14")
	_check(int(tomorrow_view["attempts"]) == 0 and int(tomorrow_view["best_score"]) == 0, "nouveau jour affiche un score vierge")
	_check(int(tomorrow_view["streak"]) == 1, "serie d'hier reste prolongeable")
	var foreign_ruleset := Daily.load_state(TEST_PATH)
	foreign_ruleset["current_id"] = "2026-07-13"
	foreign_ruleset["ruleset"] = Daily.RULESET_VERSION + 1
	foreign_ruleset["best_score"] = 999999
	var isolated_view := Daily.view_for(foreign_ruleset, "2026-07-13")
	_check(int(isolated_view["best_score"]) == 0, "best d'un autre ruleset jamais melange")

func _test_corruption_recovery() -> void:
	var valid := Daily.load_state(TEST_PATH)
	_check(Daily.save_state(valid, TEST_PATH), "etat valide recree backup")
	var file := FileAccess.open(TEST_PATH, FileAccess.WRITE)
	_check(file != null, "fichier principal accessible")
	if file != null:
		file.store_string("{ casse ,,,")
		file.close()
	var recovered := Daily.load_state(TEST_PATH)
	_check(int(recovered["best_streak"]) == 2, "backup quotidien recupere apres corruption")

func _test_runtime_contract() -> void:
	var main_file := FileAccess.open("res://main3d.gd", FileAccess.READ)
	var hud_file := FileAccess.open("res://hud3d.gd", FileAccess.READ)
	_check(main_file != null and hud_file != null, "runtime quotidien lisible")
	if main_file == null or hud_file == null:
		return
	var main_source := main_file.get_as_text()
	var hud_source := hud_file.get_as_text()
	main_file.close()
	hud_file.close()
	_check(main_source.contains("game.continues = 0"), "defi sans continue pour classement equitable")
	_check(main_source.contains("KEY_5") and main_source.contains("_start_campaign_mode(\"daily\")"), "raccourci clavier 5 branche")
	_check(main_source.contains("challenge_matches"), "checkpoint quotidien borne a sa date")
	_check(main_source.contains("game_center.enqueue_daily") and main_source.contains("daily_result.get(\"improved\""), "seul un best quotidien alimente Game Center")
	_check(hud_source.contains("title_daily_button_rect") and hud_source.contains("DEFI DU JOUR"), "bandeau quotidien visible au titre")
	_check(hud_source.contains("RANK") and hud_source.contains("daily_online_status"), "classement et statut Game Center exposes")
