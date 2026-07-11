## Test HEADLESS : core/progression.gd — VALIDATION du comportement (pas bit-exact).
## Vérifie : profil par défaut, sanitisation anti-corruption (cas pathologiques),
## roundtrip to_dict/from_dict, courbe XP/niveau, gains de partie, boutique.
## Lancer : Godot --headless --path . --script res://tests/test_progression.gd
extends SceneTree

const P := preload("res://core/progression.gd")

var _ok := true

func _fail(msg: String) -> void:
	_ok = false
	printerr("  ✗ %s" % msg)

func _check(cond: bool, msg: String) -> void:
	if not cond:
		_fail(msg)

func _initialize() -> void:
	_test_default()
	_test_corruption()
	_test_roundtrip()
	_test_level_curve()
	_test_apply_run()
	_test_shop()
	_test_medals()
	if _ok:
		print("✅ PROGRESSION GODOT OK")
	else:
		printerr("❌ PROGRESSION GODOT FAIL")
	quit(0 if _ok else 1)

# ------------------------------------------------------------------
func _test_default() -> void:
	var d := P.default_profile()
	_check(int(d["v"]) == 1, "default v")
	_check(int(d["bestStage"]) == 0, "default bestStage")
	_check(int(d["bestCompletedStage"]) == 0, "default bestCompletedStage")
	_check(int(d["runs"]) == 0, "default runs")
	_check(int(d["shards"]) == 0, "default shards")
	_check(int(d["xp"]) == 0, "default xp")
	_check(int(d["totalScore"]) == 0, "default totalScore")
	_check(int(d["wallsBroken"]) == 0, "default wallsBroken")
	_check(int(d["difficulty"]) == 1, "default difficulty=1")
	_check(d["reduceFlash"] == false, "default reduceFlash")
	_check((d["achievements"] as Array).is_empty(), "default achievements vide")
	_check((d["worldStars"] as Dictionary).is_empty(), "default worldStars vide")
	_check(d["ownedBall"] == [0], "default ownedBall=[0]")
	_check(d["ownedPaddle"] == [0], "default ownedPaddle=[0]")
	_check(int(d["ballSkin"]) == 0, "default ballSkin")
	_check(int(d["paddleSkin"]) == 0, "default paddleSkin")
	_check(String(d["lastRunId"]) == "", "default lastRunId vide")
	_check((d["stageMedals"] as Dictionary).is_empty(), "default stageMedals vide")
	_check(int((d["bestScores"] as Dictionary)["generated"]) == 0, "default best score IA = 0")
	# Normaliser le profil par défaut doit être idempotent.
	var n := P.normalize_profile(P.default_profile())
	_check(int(n["difficulty"]) == 1 and int(n["shards"]) == 0, "normalize(default) stable")

# ------------------------------------------------------------------
func _test_corruption() -> void:
	# {} vide -> tout par défaut
	var e := P.normalize_profile({})
	_check(int(e["difficulty"]) == 1, "empty -> difficulty=1")
	_check(int(e["shards"]) == 0, "empty -> shards=0")
	_check(e["ownedBall"] == [0], "empty -> ownedBall=[0]")
	_check(int(e["v"]) == 1, "empty -> v=1")

	# null / non-dict -> profil valide
	var z := P.normalize_profile(null)
	_check(int(z["difficulty"]) == 1, "null -> profil valide")
	var s := P.normalize_profile("je suis corrompu")
	_check(int(s["shards"]) == 0, "string brut -> profil valide")

	# vies record (bestStage) négative -> 0
	_check(int(P.normalize_profile({"bestStage": -5})["bestStage"]) == 0, "bestStage -5 -> 0")
	# xp = null -> 0 (Number(null)=0)
	_check(int(P.normalize_profile({"xp": null})["xp"]) == 0, "xp null -> 0")
	# xp = NaN -> 0 (non fini -> def)
	_check(int(P.normalize_profile({"xp": NAN})["xp"]) == 0, "xp NaN -> 0")
	# xp = +INF -> 0
	_check(int(P.normalize_profile({"xp": INF})["xp"]) == 0, "xp INF -> 0")
	# shards = -50 -> 0
	_check(int(P.normalize_profile({"shards": -50})["shards"]) == 0, "shards -50 -> 0")
	# difficulté hors borne haute 999 -> 2
	_check(int(P.normalize_profile({"difficulty": 999})["difficulty"]) == 2, "difficulty 999 -> 2")
	# difficulté négative -> 0
	_check(int(P.normalize_profile({"difficulty": -3})["difficulty"]) == 0, "difficulty -3 -> 0")
	# difficulté null -> 0 (Number(null)=0), distinct de absente (=1)
	_check(int(P.normalize_profile({"difficulty": null})["difficulty"]) == 0, "difficulty null -> 0")

	# types faux : string numérique coercée, string non-num -> def
	_check(int(P.normalize_profile({"runs": "100"})["runs"]) == 100, "runs '100' -> 100")
	_check(int(P.normalize_profile({"shards": "abc"})["shards"]) == 0, "shards 'abc' -> 0")
	# tableau singleton coercé (Number([7])=7)
	_check(int(P.normalize_profile({"bestStage": [7]})["bestStage"]) == 7, "bestStage [7] -> 7")
	# valeur clampée à la borne MAX
	_check(int(P.normalize_profile({"shards": 1e15})["shards"]) == P.MAX_CURRENCY, "shards 1e15 -> MAX_CURRENCY")

	# ownedBall corrompu : garde 0..4 uniques triés + force 0
	var ob: Array = P.normalize_profile({"ownedBall": [0, 1, 2, 99, -3, "x", 2]})["ownedBall"]
	_check(ob == [0, 1, 2], "ownedBall corrompu -> [0,1,2]")
	# ownedBall absent -> [0]
	_check(P.normalize_profile({})["ownedBall"] == [0], "ownedBall absent -> [0]")

	# skin équipé non possédé -> retombe sur 0
	var sk := P.normalize_profile({"ballSkin": 3, "ownedBall": [0, 1]})
	_check(int(sk["ballSkin"]) == 0, "ballSkin 3 non possédé -> 0")
	# skin équipé possédé -> conservé
	var sk2 := P.normalize_profile({"ballSkin": 1, "ownedBall": [0, 1]})
	_check(int(sk2["ballSkin"]) == 1, "ballSkin 1 possédé -> 1")
	_check(String(P.normalize_profile({"lastRunId": 123})["lastRunId"]) == "", "lastRunId non-string refuse")
	_check(String(P.normalize_profile({"lastRunId": "run-abc"})["lastRunId"]) == "run-abc", "lastRunId valide conserve")
	var medal_safe := P.normalize_profile({"stageMedals": {"generated:2": 63, "hack:1": 63, "generated:nope": 12}})
	_check(int((medal_safe["stageMedals"] as Dictionary).get("generated:2", 0)) == 63, "médaille valide conservée")
	_check((medal_safe["stageMedals"] as Dictionary).size() == 1, "clés médaille hostiles filtrées")
	_check(int(medal_safe["bestCompletedStage"]) == 2, "une médaille migre le stage terminé")
	var legacy_reached := P.normalize_profile({"bestStage": 5})
	_check(int(legacy_reached["bestCompletedStage"]) == 4, "ancien profil: stage atteint 5 = stage terminé 4")
	var scores_safe: Dictionary = P.normalize_profile({"bestScores": {"generated": 9876, "hack": 999999}})["bestScores"]
	_check(int(scores_safe["generated"]) == 9876 and not scores_safe.has("hack"), "bestScores modes connus seulement")

	# worldStars corrompu : clamp 0..3, clés invalides ignorées
	var wsp := P.normalize_profile({"worldStars": {"0": 5, "1": -2, "abc": 3, "2": 2}})
	var ws: Dictionary = wsp["worldStars"]
	_check(int(ws.get(0, -1)) == 3, "worldStars[0]=5 -> 3")
	_check(int(ws.get(1, -1)) == 0, "worldStars[1]=-2 -> 0")
	_check(int(ws.get(2, -1)) == 2, "worldStars[2]=2 -> 2")
	_check(not ws.has("abc"), "worldStars clé 'abc' ignorée")

	# achievements : ids inconnus / non-strings filtrés
	var acp: Array = P.normalize_profile({"achievements": ["first", "FAKE", 123, "rich"]})["achievements"]
	_check(acp.has("first") and acp.has("rich"), "achievements valides conservés")
	_check(not acp.has("FAKE") and not acp.has(123), "achievements bidons filtrés")
	_check(acp.size() == 2, "achievements -> exactement 2 valides")

	# reduceFlash strict === true
	_check(P.normalize_profile({"reduceFlash": 1})["reduceFlash"] == false, "reduceFlash 1 -> false")
	_check(P.normalize_profile({"reduceFlash": "true"})["reduceFlash"] == false, "reduceFlash 'true' -> false")
	_check(P.normalize_profile({"reduceFlash": true})["reduceFlash"] == true, "reduceFlash true -> true")

	# Un profil totalement vérolé reste BORNÉ sur tous les scalaires.
	var nasty := P.normalize_profile({
		"bestStage": -999, "runs": NAN, "shards": -1e9, "xp": "boom",
		"totalScore": [1, 2, 3], "wallsBroken": null, "difficulty": 42,
		"ballSkin": 88, "ownedPaddle": "nope", "worldStars": "nope", "achievements": "nope",
	})
	_check(int(nasty["bestStage"]) >= 0 and int(nasty["bestStage"]) <= P.MAX_STAGE, "nasty bestStage borné")
	_check(int(nasty["shards"]) == 0, "nasty shards -> 0")
	_check(int(nasty["xp"]) == 0, "nasty xp 'boom' -> 0")
	_check(int(nasty["difficulty"]) == 2, "nasty difficulty 42 -> 2")
	_check(int(nasty["ballSkin"]) == 0, "nasty ballSkin 88 non possédé -> 0")
	_check(nasty["ownedPaddle"] == [0], "nasty ownedPaddle 'nope' -> [0]")
	_check((nasty["worldStars"] as Dictionary).is_empty(), "nasty worldStars 'nope' -> {}")
	_check((nasty["achievements"] as Array).is_empty(), "nasty achievements 'nope' -> []")

# ------------------------------------------------------------------
func _test_roundtrip() -> void:
	# Profil valide construit puis muté par une partie.
	var p := P.normalize_profile({"shards": 320, "ownedBall": [0, 2], "ballSkin": 2, "difficulty": 2})
	P.apply_run(p, {"score": 3000, "stageReached": 5, "wallsBroken": 10})
	var snap := P.to_dict(p)
	var back := P.from_dict(snap)
	# La sérialisation ne doit pas modifier le snapshot source (copie profonde).
	_check(snap["worldStars"] != null, "to_dict snapshot non nul")
	# Champs clés préservés par le roundtrip.
	_check(int(back["shards"]) == int(p["shards"]), "roundtrip shards")
	_check(int(back["xp"]) == int(p["xp"]), "roundtrip xp")
	_check(int(back["bestStage"]) == int(p["bestStage"]), "roundtrip bestStage")
	_check(int(back["difficulty"]) == int(p["difficulty"]), "roundtrip difficulty")
	_check(int(back["ballSkin"]) == 2, "roundtrip ballSkin")
	_check(back["ownedBall"] == p["ownedBall"], "roundtrip ownedBall")
	_check(P.total_stars(back) == P.total_stars(p), "roundtrip totalStars")
	# Idempotence : re-normaliser un profil déjà valide ne change rien.
	var renorm := P.normalize_profile(back)
	_check(int(renorm["shards"]) == int(back["shards"]), "normalize idempotent shards")
	_check(renorm["worldStars"] == back["worldStars"], "normalize idempotent worldStars")

# ------------------------------------------------------------------
func _test_level_curve() -> void:
	# Cas durcis : entrée non finie / <=0 -> niveau 1.
	_check(int(P.level_info(0.0)["level"]) == 1, "level_info(0)=1")
	_check(int(P.level_info(-5.0)["level"]) == 1, "level_info(-5)=1")
	_check(int(P.level_info(NAN)["level"]) == 1, "level_info(NaN)=1")
	_check(int(P.level_info(INF)["level"]) == 1, "level_info(INF)=1")
	var l0: Dictionary = P.level_info(0.0)
	_check(float(l0["next"]) == 300.0 and float(l0["cur"]) == 0.0, "level_info(0) bornes")

	# Seuil exact : 150*L*(L-1). xp=300 -> niveau 2 (150*2*1=300 atteint).
	_check(int(P.level_info(300.0)["level"]) == 2, "xp 300 -> niveau 2")
	# Niveau 10 atteint à xp >= 150*10*9 = 13500.
	_check(int(P.level_info(13500.0)["level"]) >= 10, "xp 13500 -> niveau >= 10")
	_check(int(P.level_info(13499.0)["level"]) < 10, "xp 13499 -> niveau < 10")

	# Monotonie + frac bornée [0,1] sur un balayage.
	var prev := 0
	for i in 60:
		var xp := float(i) * 500.0
		var info: Dictionary = P.level_info(xp)
		var lv := int(info["level"])
		var frac := float(info["frac"])
		_check(lv >= prev, "level monotone à xp=%f (%d < %d)" % [xp, lv, prev])
		_check(frac >= 0.0 and frac <= 1.0, "frac borné à xp=%f (%f)" % [xp, frac])
		_check(lv >= 1, "level >= 1 à xp=%f" % xp)
		prev = lv

	# xp géant : pas de freeze, niveau borné par la garde de boucle.
	var big: Dictionary = P.level_info(1e18)
	_check(int(big["level"]) >= 1 and int(big["level"]) <= 200000, "xp géant -> niveau borné")

# ------------------------------------------------------------------
func _test_apply_run() -> void:
	var p := P.default_profile()
	var r := P.apply_run(p, {"score": 3000, "stageReached": 5, "wallsBroken": 10})
	# Budget : progression fixe + petite part du score, plafonnée par stage.
	_check(int(r["shards"]) == 31, "gain shards = 31 (got %d)" % int(r["shards"]))
	_check(int(r["xp"]) == 230, "gain xp = 230 (got %d)" % int(r["xp"]))
	_check(bool(r["newRecord"]) == true, "newRecord true")
	# État muté.
	_check(int(p["runs"]) == 1, "runs -> 1")
	_check(int(p["shards"]) == 31, "shards -> 31")
	_check(int(p["xp"]) == 230, "xp -> 230")
	_check(int(p["bestStage"]) == 5, "bestStage -> 5")
	_check(int(p["totalScore"]) == 3000, "totalScore -> 3000")
	_check(int(p["wallsBroken"]) == 10, "wallsBroken -> 10")
	# Étoiles par monde : reached=5 -> monde0 plein (3), monde1 = 1.
	var ws: Dictionary = p["worldStars"]
	_check(int(ws.get(0, -1)) == 3, "worldStars[0] = 3")
	_check(int(ws.get(1, -1)) == 1, "worldStars[1] = 1")
	_check(P.total_stars(p) == 4, "totalStars = 4")
	# Succès débloqués : first + stage5 (pas breaker, pas rich).
	var names: Array = r["newAchievements"]
	_check(names.has("Première lueur"), "succès 'first'")
	_check(names.has("Stage 5"), "succès 'stage5'")
	_check(not names.has("Casseur (50 murs)"), "pas 'breaker'")
	_check(p["achievements"].has("first") and p["achievements"].has("stage5"), "achievements persistés")

	# Deuxième partie meilleure : record + cumuls monotones, succès non re-déclenchés.
	var shards_before := int(p["shards"])
	var r2 := P.apply_run(p, {"score": 6000, "stageReached": 12, "wallsBroken": 45})
	_check(bool(r2["newRecord"]) == true, "2e run newRecord")
	_check(int(p["bestStage"]) == 12, "bestStage -> 12")
	_check(int(p["shards"]) > shards_before, "shards cumul croissant")
	_check(int(r2["shards"]) >= 0 and int(r2["xp"]) >= 0, "gains non négatifs")
	var names2: Array = r2["newAchievements"]
	_check(not names2.has("Première lueur"), "'first' pas re-déclenché")
	_check(names2.has("Stage 10"), "succès 'stage10' au stage 12")

	# Partie nulle (score 0, stage 1) : gains minimaux, jamais négatifs.
	var p3 := P.default_profile()
	var r3 := P.apply_run(p3, {"score": 0, "stageReached": 1, "wallsBroken": 0})
	_check(int(r3["shards"]) == 6, "stage1 score0 -> shards 6")
	_check(int(r3["xp"]) == 40, "stage1 score0 -> xp 40")
	_check(int(p3["worldStars"].get(0, -1)) == 1, "stage1 -> worldStars[0]=1")

	# Un continue peut atteindre un record absolu tout en ne récompensant que les stages du segment.
	var p4 := P.default_profile()
	var r4 := P.apply_run(p4, {"score": 300, "stageReached": 12, "rewardStage": 2, "wallsBroken": 1})
	_check(int(r4["shards"]) == 12, "rewardStage: 2*6 éclats, score sous le pas")
	_check(int(r4["xp"]) == 83, "rewardStage: 2*40 XP + 3 XP de score")
	_check(int(p4["bestStage"]) == 12, "rewardStage ne réduit pas le record absolu")

	# Le score explosif reste utile, mais ne peut plus farmer l'économie ni les niveaux.
	var capped := P.run_rewards(P.MAX_SCALAR, 5)
	_check(int(capped["shards"]) == 50, "cinq stages plafonnent les éclats à 50")
	_check(int(capped["xp"]) == 600, "cinq stages plafonnent l'XP à 600")
	var hostile := P.default_profile()
	var hostile_reward := P.apply_run(hostile, {"score": 1e100, "stageReached": 1, "rewardStage": 5, "wallsBroken": -99})
	_check(int(hostile_reward["shards"]) == 50 and int(hostile_reward["xp"]) == 600, "run hostile borné avant conversion entière")
	_check(int(hostile["bestStage"]) == 1 and int(hostile["wallsBroken"]) == 0, "scalaires hostiles bornés")
	var saturated := P.normalize_profile({"shards": P.MAX_CURRENCY, "xp": P.MAX_CURRENCY, "totalScore": P.MAX_SCALAR, "wallsBroken": P.MAX_SCALAR, "runs": P.MAX_SCALAR})
	P.apply_run(saturated, {"score": P.MAX_SCALAR, "stageReached": 5, "wallsBroken": P.MAX_SCALAR})
	_check(int(saturated["shards"]) == P.MAX_CURRENCY and int(saturated["xp"]) == P.MAX_CURRENCY, "monnaies saturent sans overflow")
	_check(int(saturated["totalScore"]) == P.MAX_SCALAR and int(saturated["wallsBroken"]) == P.MAX_SCALAR, "cumuls saturent sans overflow")

# ------------------------------------------------------------------
func _test_shop() -> void:
	var p := P.normalize_profile({"shards": 500})
	# Achat Or (idx 1, prix 200) : ok, débité, possédé, équipé.
	_check(P.buy_or_equip(p, "ball", 1) == true, "achat ball 1 ok")
	_check(int(p["shards"]) == 300, "shards 500-200 = 300")
	_check(p["ownedBall"].has(1), "ball 1 possédé")
	_check(int(p["ballSkin"]) == 1, "ball 1 équipé")
	# Ré-équiper un skin déjà possédé : pas de débit.
	_check(P.buy_or_equip(p, "ball", 1) == true, "ré-équip ball 1 ok")
	_check(int(p["shards"]) == 300, "ré-équip ne débite pas")
	# Pas assez d'éclats (Plasma idx 4, prix 850 > 300) : refus, rien ne change.
	_check(P.buy_or_equip(p, "ball", 4) == false, "achat ball 4 refusé (pauvre)")
	_check(int(p["shards"]) == 300, "refus n'altère pas les shards")
	_check(not p["ownedBall"].has(4), "ball 4 non possédé après refus")
	# Index invalide -> false.
	_check(P.buy_or_equip(p, "ball", 99) == false, "idx 99 invalide")
	_check(P.buy_or_equip(p, "ball", -1) == false, "idx -1 invalide")
	var before_hostile := p.duplicate(true)
	_check(P.buy_or_equip(p, "hostile", 1) == false and p == before_hostile, "type boutique inconnu refusé sans mutation")
	# Paddle indépendant de ball.
	_check(P.buy_or_equip(p, "paddle", 1) == true, "achat paddle 1 ok (prix 150)")
	_check(int(p["shards"]) == 150, "shards 300-150 = 150")
	_check(int(p["paddleSkin"]) == 1, "paddle 1 équipé")
	_check(int(p["ballSkin"]) == 1, "ballSkin inchangé par achat paddle")

# ------------------------------------------------------------------
func _test_medals() -> void:
	var p := P.default_profile()
	var first := P.apply_stage_medals(p, "generated", 3, 43) # temps OR, précision SILVER, rebonds SILVER
	_check(bool(first["improved"]), "première médaille améliore")
	_check(int(first["delta"]) == 7, "première médaille = 7 points")
	_check(int(p["bestCompletedStage"]) == 3, "médaille valide le stage terminé")
	# Deuxième passage : améliore uniquement précision vers OR, sans perdre les autres axes.
	var second := P.apply_stage_medals(p, "generated", 3, 15)
	_check(int(second["delta"]) == 1, "amélioration d'un axe = +1")
	_check(P.total_medal_points(p) == 8, "total médaille fusionné = 8")
	_check(P.note_best_score(p, "generated", 5000), "nouveau meilleur score")
	_check(not P.note_best_score(p, "generated", 4000), "score inférieur ignoré")
	_check(P.best_score(p, "generated") == 5000, "meilleur score conservé")
	var chapter := P.chapter_info({"bestStage": 9}, 50)
	_check(int(chapter["current"]) == 3 and int(chapter["count"]) == 13, "stage 9 = chapitre 3/13")
