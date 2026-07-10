## Test HEADLESS : platform/storage.gd — persistance disque du profil sous user://.
## Vérifie : roundtrip save/load, fichier absent -> défaut, fichier corrompu -> défaut
## (pas de crash), et survie d'un profil modifié (bestStage/shards) au roundtrip.
## Tout passe par un chemin de TEST isolé, nettoyé avant et après.
## Lancer : Godot --headless --path . --script res://tests/test_storage.gd
extends SceneTree

const S := preload("res://platform/storage.gd")
const P := preload("res://core/progression.gd")

## Chemin isolé : ne touche JAMAIS la vraie sauvegarde Storage.PATH.
const TEST_PATH := "user://test_storage_profile.json"

var _ok := true

func _fail(msg: String) -> void:
	_ok = false
	printerr("  ✗ %s" % msg)

func _check(cond: bool, msg: String) -> void:
	if not cond:
		_fail(msg)

func _write_raw(path: String, content: String) -> void:
	var f: FileAccess = FileAccess.open(path, FileAccess.WRITE)
	if f == null:
		_fail("impossible d'écrire le fichier de test %s" % path)
		return
	f.store_string(content)
	f.close()

func _initialize() -> void:
	S.clear(TEST_PATH)  # état propre garanti

	_test_missing_file()
	_test_roundtrip()
	_test_corruption()
	_test_modified_survives()
	_test_corruption_recovery()

	S.clear(TEST_PATH)  # nettoyage final
	_check(not FileAccess.file_exists(TEST_PATH), "clear() supprime bien le fichier")
	_check(not FileAccess.file_exists(TEST_PATH + ".bak"), "clear() supprime aussi le .bak")

	if _ok:
		print("✅ STORAGE GODOT OK")
	else:
		printerr("❌ STORAGE GODOT FAIL")
	quit(0 if _ok else 1)

# ------------------------------------------------------------------
## Fichier absent -> profil par défaut valide.
func _test_missing_file() -> void:
	S.clear(TEST_PATH)
	_check(not FileAccess.file_exists(TEST_PATH), "pré-condition : fichier absent")
	var p := S.load_profile(TEST_PATH)
	var def := P.default_profile()
	_check(int(p["v"]) == 1, "absent -> v=1")
	_check(int(p["difficulty"]) == 1, "absent -> difficulty=1 (défaut)")
	_check(int(p["shards"]) == 0, "absent -> shards=0")
	_check(int(p["bestStage"]) == 0, "absent -> bestStage=0")
	_check(p["ownedBall"] == def["ownedBall"], "absent -> ownedBall défaut [0]")
	_check((p["achievements"] as Array).is_empty(), "absent -> achievements vide")

# ------------------------------------------------------------------
## save puis load = roundtrip : les champs clés survivent.
func _test_roundtrip() -> void:
	# Profil non trivial : muté par une partie pour peupler worldStars/achievements.
	var p := P.normalize_profile({"shards": 320, "ownedBall": [0, 2], "ballSkin": 2, "difficulty": 2})
	P.apply_run(p, {"score": 3000, "stageReached": 5, "wallsBroken": 10})
	P.apply_stage_medals(p, "generated", 2, 43)
	P.note_best_score(p, "generated", 3456)

	var saved := S.save_profile(p, TEST_PATH)
	_check(saved == true, "save_profile renvoie true")
	_check(FileAccess.file_exists(TEST_PATH), "save_profile crée le fichier")
	# L'écriture atomique ne doit pas laisser de .tmp orphelin.
	_check(not FileAccess.file_exists(TEST_PATH + ".tmp"), "save atomique : pas de .tmp résiduel")

	var back := S.load_profile(TEST_PATH)
	_check(int(back["shards"]) == int(p["shards"]), "roundtrip shards")
	_check(int(back["xp"]) == int(p["xp"]), "roundtrip xp")
	_check(int(back["bestStage"]) == int(p["bestStage"]), "roundtrip bestStage")
	_check(int(back["difficulty"]) == 2, "roundtrip difficulty=2")
	_check(int(back["ballSkin"]) == 2, "roundtrip ballSkin=2")
	_check(back["ownedBall"] == p["ownedBall"], "roundtrip ownedBall")
	_check(int(back["totalScore"]) == int(p["totalScore"]), "roundtrip totalScore")
	# worldStars : clés int sérialisées en string JSON, re-coercées par normalize.
	_check(P.total_stars(back) == P.total_stars(p), "roundtrip totalStars (worldStars)")
	_check(P.total_stars(back) > 0, "worldStars non vide après roundtrip")
	# achievements préservés.
	_check(back["achievements"].has("first"), "roundtrip achievement 'first'")
	_check(back["achievements"].has("stage5"), "roundtrip achievement 'stage5'")
	_check(int((back["stageMedals"] as Dictionary).get("generated:2", 0)) == 43, "roundtrip médaille de stage")
	_check(P.best_score(back, "generated") == 3456, "roundtrip meilleur score")

# ------------------------------------------------------------------
## Fichier corrompu (JSON invalide, ou JSON valide mais pas un objet) -> défaut, pas de crash.
func _test_corruption() -> void:
	S.clear(TEST_PATH)  # purge un éventuel .bak laissé par le roundtrip -> corrompu+sans backup = défaut
	# 1) JSON syntaxiquement invalide.
	_write_raw(TEST_PATH, "{ ceci n'est : pas du JSON ,,, ")
	var p1 := S.load_profile(TEST_PATH)
	_check(int(p1["difficulty"]) == 1, "JSON invalide -> difficulty=1")
	_check(int(p1["shards"]) == 0, "JSON invalide -> shards=0")
	_check(p1["ownedBall"] == [0], "JSON invalide -> ownedBall=[0]")

	# 2) JSON valide mais pas un objet (array).
	_write_raw(TEST_PATH, "[1, 2, 3]")
	var p2 := S.load_profile(TEST_PATH)
	_check(int(p2["difficulty"]) == 1, "JSON array -> difficulty=1")
	_check(int(p2["shards"]) == 0, "JSON array -> shards=0")

	# 3) JSON valide mais scalaire ("null"/nombre brut).
	_write_raw(TEST_PATH, "null")
	var p3 := S.load_profile(TEST_PATH)
	_check(int(p3["v"]) == 1, "JSON null -> profil valide v=1")

	# 4) Fichier vide.
	_write_raw(TEST_PATH, "")
	var p4 := S.load_profile(TEST_PATH)
	_check(int(p4["bestStage"]) == 0, "fichier vide -> profil valide par défaut")

	# 5) Objet JSON vérolé (types faux) : doit être sanitisé, jamais crasher.
	_write_raw(TEST_PATH, '{"shards": "boom", "bestStage": -99, "difficulty": 999, "ownedBall": "nope"}')
	var p5 := S.load_profile(TEST_PATH)
	_check(int(p5["shards"]) == 0, "objet vérolé -> shards=0")
	_check(int(p5["bestStage"]) == 0, "objet vérolé -> bestStage borné à 0")
	_check(int(p5["difficulty"]) == 2, "objet vérolé -> difficulty clampée à 2")
	_check(p5["ownedBall"] == [0], "objet vérolé -> ownedBall=[0]")

# ------------------------------------------------------------------
## Un profil modifié (bestStage=42, shards=999) survit intact au roundtrip.
func _test_modified_survives() -> void:
	var p := P.normalize_profile({"bestStage": 42, "shards": 999, "xp": 13500, "wallsBroken": 77})
	_check(int(p["bestStage"]) == 42, "pré : bestStage=42")
	_check(int(p["shards"]) == 999, "pré : shards=999")

	var saved := S.save_profile(p, TEST_PATH)
	_check(saved == true, "save profil modifié ok")

	var back := S.load_profile(TEST_PATH)
	_check(int(back["bestStage"]) == 42, "modifié -> bestStage=42 survit")
	_check(int(back["shards"]) == 999, "modifié -> shards=999 survit")
	_check(int(back["xp"]) == 13500, "modifié -> xp=13500 survit")
	_check(int(back["wallsBroken"]) == 77, "modifié -> wallsBroken=77 survit")
	# Niveau dérivé cohérent (xp 13500 -> niveau >= 10).
	_check(int(P.level_info(float(back["xp"]))["level"]) >= 10, "modifié -> niveau dérivé >= 10")

# ------------------------------------------------------------------
## Fichier PRINCIPAL corrompu mais .bak valide -> on RÉCUPÈRE le backup (pas le défaut).
func _test_corruption_recovery() -> void:
	S.clear(TEST_PATH)
	var p := P.normalize_profile({"bestStage": 17, "shards": 555})
	_check(S.save_profile(p, TEST_PATH), "recovery: save crée main + .bak")
	_check(FileAccess.file_exists(TEST_PATH + ".bak"), "recovery: .bak bien créé")
	# Corrompt le fichier PRINCIPAL (le .bak reste valide).
	_write_raw(TEST_PATH, "{ corrompu ,,, ")
	var back := S.load_profile(TEST_PATH)
	_check(int(back["bestStage"]) == 17, "recovery: bestStage récupéré du .bak")
	_check(int(back["shards"]) == 555, "recovery: shards récupéré du .bak")
