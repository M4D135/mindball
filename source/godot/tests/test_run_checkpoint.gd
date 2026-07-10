## Contrat de reprise : normalisation hostile, roundtrip atomique, terminal idempotent et backup.
extends SceneTree

const Checkpoint := preload("res://platform/run_checkpoint.gd")
const TEST_PATH := "user://test_ricochey_run_checkpoint.json"

var _ok := true


func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  ✗ %s" % message)


func _write_raw(path: String, content: String) -> void:
	var file := FileAccess.open(path, FileAccess.WRITE)
	if file != null:
		file.store_string(content)
		file.close()


func _initialize() -> void:
	Checkpoint.clear(TEST_PATH)
	_check(Checkpoint.normalize(null).is_empty(), "null refuse")
	_check(Checkpoint.normalize({"run_id": "", "mode": "generated"}).is_empty(), "id vide refuse")
	_check(Checkpoint.normalize({"run_id": "x", "mode": "triche"}).is_empty(), "mode inconnu refuse")
	_check(Checkpoint.normalize({"run_id": "daily-x", "mode": "daily"}).is_empty(), "defi sans date refuse")
	_check(Checkpoint.normalize({"run_id": "daily-x", "mode": "daily", "challenge_id": "2026-02-30", "challenge_ruleset": 1}).is_empty(), "date defi invalide refusee")
	_check(Checkpoint.normalize({"run_id": "daily-x", "mode": "daily", "challenge_id": "2026-07-10"}).is_empty(), "defi sans ruleset refuse")

	var active := Checkpoint.make_active("run-42", "generated", {
		"stage": 7,
		"score": 3450,
		"lives": 4,
		"walls_broken": 12,
		"continues": 2,
		"difficulty": 2,
		"stage_time": 71.5,
		"baseline_score": 1000,
		"baseline_walls": 3,
		"baseline_stage": 4,
	})
	_check(String(active.get("status", "")) == "active", "checkpoint actif")
	_check(int(active.get("stage", 0)) == 7, "stage conserve")
	_check(Checkpoint.save(active, TEST_PATH), "écriture atomique")
	_check(not FileAccess.file_exists(TEST_PATH + ".tmp"), "aucun tmp orphelin")
	var loaded := Checkpoint.load(TEST_PATH)
	_check(String(loaded.get("run_id", "")) == "run-42", "run_id roundtrip")
	_check(int(loaded.get("score", 0)) == 3450, "score roundtrip")
	_check(is_equal_approx(float(loaded.get("stage_time", 0.0)), 71.5), "temps roundtrip")

	var terminal := Checkpoint.make_terminal(loaded, {
		"final_score": 5100,
		"final_walls": 20,
		"final_stage": 9,
		"reward_score": 4100,
		"reward_walls": 17,
		"reward_stage": 6,
	})
	_check(String(terminal.get("status", "")) == "terminal", "terminal marque")
	_check(int(terminal.get("reward_score", 0)) == 4100, "récompense terminale")
	_check(Checkpoint.save(terminal, TEST_PATH), "terminal sauve")

	# Le principal cassé doit revenir au dernier backup valide.
	_write_raw(TEST_PATH, "{ JSON casse ,,,")
	var recovered := Checkpoint.load(TEST_PATH)
	_check(String(recovered.get("status", "")) == "terminal", "backup récupère terminal")
	_check(int(recovered.get("final_stage", 0)) == 9, "backup conserve stage final")

	# Les valeurs hostiles restent bornées.
	var bounded := Checkpoint.normalize({
		"run_id": "safe",
		"mode": "infinite",
		"stage": -50,
		"score": 1e30,
		"lives": 999,
		"continues": -5,
		"difficulty": 99,
		"stage_time": INF,
	})
	_check(int(bounded.get("stage", 0)) == 1, "stage borne")
	_check(int(bounded.get("score", 0)) == Checkpoint.MAX_SCALAR, "score borne")
	_check(int(bounded.get("lives", 0)) == Checkpoint.MAX_LIVES, "vies bornees")
	_check(int(bounded.get("continues", -1)) == 0, "continues bornes")
	_check(int(bounded.get("difficulty", -1)) == 2, "difficulté bornée")
	_check(is_equal_approx(float(bounded.get("stage_time", 0.0)), 60.0), "infini retombe sur défaut")

	var daily := Checkpoint.make_active("daily-1", "daily", {
		"challenge_id": "2026-07-10",
		"challenge_ruleset": 1,
		"stage": 4,
		"score": 2200,
		"difficulty": 1,
	})
	_check(not daily.is_empty() and String(daily.get("challenge_id", "")) == "2026-07-10", "checkpoint quotidien date")
	_check(int(daily.get("challenge_ruleset", 0)) == 1, "checkpoint quotidien ruleset")
	var daily_terminal := Checkpoint.make_terminal(daily, {
		"final_score": 3200,
		"final_stage": 5,
		"challenge_complete": true,
	})
	_check(bool(daily_terminal.get("challenge_complete", false)), "victoire quotidienne terminale conservee")

	Checkpoint.clear(TEST_PATH)
	_check(not FileAccess.file_exists(TEST_PATH), "clear principal")
	_check(not FileAccess.file_exists(TEST_PATH + ".bak"), "clear backup")
	if _ok:
		print("✅ RUN CHECKPOINT: reprise atomique + terminal idempotent")
	else:
		printerr("❌ RUN CHECKPOINT FAIL")
	quit(0 if _ok else 1)
